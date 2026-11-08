/*
 * D00: EdLib packed module player implementation for RoboPlay
 */

#include <string.h>

#include "player_interface.h"
#include "d00.h"

/*
 * Reads a little-endian word from packed song data.
 */
#define LE_WORD(p) (*(p))

/* =========================================================
 * RoboPlay player interface
 * ========================================================= */

/* =========================================================
 * Player interface: get_player_info
 *
 * Return a short string identifying this player implementation.
 * ========================================================= */
const char* get_player_info(void)
{
  return "EdLib packed module player V1.1 by RoboSoft";
}

/* =========================================================
 * Player interface: get_song_title
 *
 * Return the title of the currently loaded song.
 * ========================================================= */
const char* get_song_title(void)
{
  if(g_version >= D00_VERSION_2)
    return g_header->songname;
  else
    return "-";
}

/* =========================================================
 * Player interface: get_song_author
 *
 * Return the author of the currently loaded song.
 * ========================================================= */
const char* get_song_author(void)
{
  if(g_version >= D00_VERSION_2)
    return g_header->author;
  else
    return "-";
}

/* =========================================================
 * Player interface: get_song_description
 *
 * Get additional description of currently loaded song
 * ========================================================= */
const char* get_song_description(void)
{
  if(*g_song_description)
    return g_song_description;
  else
    return "-";
}

/* =========================================================
 * Player interface: get_subsongs
 *
 * Returns the number of subsongs in the currently loaded file.
 * Note: This format does not support subsongs, so this function
 * returns a fixed value of 0.
 * ========================================================= */
uint8_t get_subsongs(void)
{
  if(g_version >= D00_VERSION_2)
    return g_header->subsongs;
  else
    return g_header_v1->subsongs;
}

/* =========================================================
 * Player interface: get_refresh_rate
 *
 * Returns the playback refresh rate required by this player in Hz.
 * ========================================================= */
float get_refresh_rate(void)
{
  if(g_version >= D00_VERSION_2)
    return g_header->speed;
  else
    return g_header_v1->speed;
}

/* =========================================================
 * Player interface: load
 *
 * Loads the specified D00 file.
 * Returns true on success, false on failure.
 * ========================================================= */
bool load(const char *file_name)
{  
  // Read the module into the currently mapped song-data segment.
  g_song_data = SONG_BASE;

  g_player_interface->file_open(file_name);
  uint16_t bytes_read = g_player_interface->file_read_to_segment(0, SONG_DATA_SIZE);
  g_song_data[bytes_read] = '\0';
  g_player_interface->file_close();

  g_header    = (D00_HEADER *)g_song_data;
  g_header_v1 = (D00_HEADER_V1 *)g_song_data;

  bool version_1 = false;

  // Detect the newer header first, then fall back to the v0/v1 layout.
  if(strncmp(g_header->id, D00_HEADER_SIGNATURE, D00_HEADER_SIGNATURE_LENGTH) ||
     g_header->type || !g_header->subsongs || g_header->soundcard)
  {
    if(g_header_v1->version > D00_VERSION_1 || !g_header_v1->subsongs) return false;
    version_1 = true;
  }

  // D00 playback uses the OPL2 register interface.
  g_player_interface->use_audio_type(AUDIO_TYPE_OPL2);

  if(version_1)
  {
    /* Resolve fields from the version 0/1 header. */
    g_version = g_header_v1->version;
    g_song_description = (uint8_t *)(g_song_data + LE_WORD(&g_header_v1->song_description));
    g_inst = (INSTRUMENT_DATA *)(g_song_data + LE_WORD(&g_header_v1->instrument_data));
    g_sequence_data = (uint16_t *)(g_song_data + LE_WORD(&g_header_v1->sequence_data));       
  }
  else
  {
    /* Resolve fields from the version 2+ header and trim padded names. */
    g_version = g_header->version;
    g_song_description = (uint8_t *)(g_song_data + LE_WORD(&g_header->song_description));
    g_inst = (INSTRUMENT_DATA *)(g_song_data + LE_WORD(&g_header->instrument_data));
    g_sequence_data = (uint16_t *)(g_song_data + LE_WORD(&g_header->sequence_data));

    for(int i = D00_NAME_LAST_INDEX; i >= 0; i--)
    {
            if(g_header->songname[i] == ' ') g_header->songname[i] = '\0';
        if(g_header->author[i] == ' ') g_header->author[i] = '\0';
    }
  }

  // Older versions and newer versions store optional effects differently.
  switch(g_version)
  {
    case D00_VERSION_0:
      g_level_pulse = 0;
      g_spfx = 0;
      /* V0 files default to 70Hz */
      g_header_v1->speed = D00_LEGACY_DEFAULT_REFRESH;
      break;
    case D00_VERSION_1:
      g_level_pulse = (LEVEL_PULSE_DATA *)(g_song_data + LE_WORD(&g_header_v1->lpulptr));
      g_spfx = 0;
      break;
    case D00_VERSION_2:
      g_level_pulse = (LEVEL_PULSE_DATA *)(g_song_data + LE_WORD(&g_header->spfx_data));
      g_spfx = 0;
      break;
    case D00_VERSION_3:
      g_spfx = 0;
      g_level_pulse = 0;
      break;
    case D00_VERSION_4:
      g_spfx = (SPFX_DATA *)(g_song_data + LE_WORD(&g_header->spfx_data));
      g_level_pulse = 0;
      break;
  }

  // Remove trailing format padding from the module description.
  uint8_t *str;
  if((str = strstr(g_song_description, D00_DESCRIPTION_PADDING)))
  {
    while((*str == D00_FORMAT_PADDING_BYTE || *str == ' ') && str >= g_song_description)
    {
      *str = '\0'; str--;
    }
  }

  return true;
}

/* =========================================================
 * Player interface: rewind
 *
 * Rewinds the player to the start of the specified subsong.
 * ========================================================= */
void rewind(const int8_t subsong)
{
  g_song_end = false;
  g_current_subsong = subsong;

  memset(g_channel_info, 0, sizeof(g_channel_info));
  memset(g_opl_register_valid, 0, sizeof(g_opl_register_valid));

  /* Silence any notes left active by the previous arrangement. */
  for(uint8_t i = 0; i < NR_OF_CHANNELS; i++)
    opl_write(OPL_REG_KEYON_BLOCK + i, 0);

  ARRANGEMENT *arrangement_data;
  if(g_version >= D00_VERSION_2)
    arrangement_data = (ARRANGEMENT *)(g_song_data + LE_WORD(&g_header->arrangement_data));
  else
    arrangement_data = (ARRANGEMENT *)(g_song_data + LE_WORD(&g_header_v1->arrangement_data));

  for(uint8_t i = 0; i< NR_OF_CHANNELS; i++) 
  {
    CHANNEL_DATA *ch = &g_channel_info[i];
    if(LE_WORD(&arrangement_data[g_current_subsong].ptr[i]))
    {
      // A non-zero arrangement pointer enables this channel's order list.
      ch->speed = LE_WORD((uint16_t *)(g_song_data + LE_WORD(&arrangement_data[g_current_subsong].ptr[i])));
      ch->order_list = (uint16_t *)(g_song_data + LE_WORD(&arrangement_data[g_current_subsong].ptr[i]) + 2);
    } 
    else 
    {                    
      // A zero pointer leaves this channel inactive.
      ch->speed = 0;
      ch->order_list = 0;
    }

    ch->ispfx = NO_SPFX; 
    ch->spfx = NO_SPFX;
    
    ch->ilevpuls = NO_LEVEL_PULSE;
    ch->levpuls = NO_LEVEL_PULSE;
    
    ch->cvol = arrangement_data[g_current_subsong].volume[i] & D00_ARRANGEMENT_VOLUME_MASK;
    ch->vol = ch->cvol;
  }   
}

/* =========================================================
 * Player interface: update
 *
 * Advances song playback by one tick.
 * Returns true while the song is still playing, false when 
 * playback has ended.
 * ========================================================= */
bool update(void)
{
  // First handle FX updates
  update_fx();

  // Continue song
  for(uint8_t c = 0; c < NR_OF_CHANNELS; c++)
  {
    CHANNEL_DATA *ch = &g_channel_info[c];
    if((g_version < D00_VERSION_3 && ch->del) ||
       (g_version >= D00_VERSION_3 && ch->del <= D00_PACKED_DELAY_MASK))
    {
      // V4: Hard restart SR
      if(g_version == D00_VERSION_4)
      {
        INSTRUMENT_DATA *in = &g_inst[ch->inst];
        if(ch->del == in->timer)
        {
          /* Restore the instrument sustain/release value before its next note. */
          if(ch->nextnote)
              opl_write(
                  OPL_REG_SUSTAIN_RELEASE + 3 + OPL_OPERATOR_OFFSET[c],
                  in->sr);
        }
      }
      
      if(g_version < D00_VERSION_3)
        ch->del--;
      else if(ch->speed)
        ch->del += ch->speed;
      else 
      {
        ch->sequence_end = true;
        continue;
      }
    }
    else 
    {
      if(ch->speed) 
      {
        if(g_version < D00_VERSION_3)
          ch->del = ch->speed;
        else 
        {
          ch->del &= D00_PACKED_DELAY_MASK;
          ch->del += ch->speed;
        }
      }
      else 
      {
        ch->sequence_end = true;
        continue;
      }
      if(ch->rhcount) 
      {
        // Wait out the remaining duration of a REST or HOLD event.
        ch->rhcount--;
        continue;
      }

      bool process_order = true;
      while(process_order)
      {
        uint16_t order = LE_WORD(&ch->order_list[ch->order_pos]);

        if(order == D00_PACKED_ORDER_END)
        {
          // End marker for this channel's order sequence.
          ch->sequence_end = true;
          process_order = false;
        }
        else if(order == D00_PACKED_ORDER_JUMP)
        {
          // Jump marker: the following word gives the destination order.
          ch->order_pos = LE_WORD(&ch->order_list[ch->order_pos + 1]);
          ch->sequence_end = true;
        }
        else
        {
          uint8_t order_hi = order >> D00_ORDER_HIGH_BYTE_SHIFT;
          if(order_hi >= D00_ORDER_SPEED_FLAG)
          {
            // Set speed
            ch->speed = order & D00_PACKED_BYTE_MASK;
            order = LE_WORD(&ch->order_list[ch->order_pos - 1]);
            ch->order_pos++;
          }
          else if(order_hi >= D00_ORDER_CONTROL_FLAG)
          {
            // Transpose track
            ch->transpose = order & D00_PACKED_BYTE_MASK;
            if((order & D00_ORDER_NEGATIVE_TRANSPOSE_FLAG) != 0)
              ch->transpose = -ch->transpose;
            order = LE_WORD(&ch->order_list[++ch->order_pos]);
          }

          uint16_t *pattern = (uint16_t *)(g_song_data + LE_WORD(&g_sequence_data[order]));
          ch->fxflag = 0;

          bool process_pattern = true;
          while(process_pattern)
          {
            // V0: Always initialize rhcount
            if(g_version == D00_VERSION_0)
              ch->rhcount = ch->irhcount;

            uint16_t pattern_pos = LE_WORD(&pattern[ch->pattern_pos]);
            if(pattern_pos == D00_PACKED_PATTERN_END)
            {
              // Move to the next order after reaching the pattern terminator.
              ch->pattern_pos = 0;
              ch->order_pos++;
              process_pattern = false;
              process_order = true;
            }
            else
            {
              uint8_t  count  = HIBYTE(pattern_pos);
              uint8_t  note = LOBYTE(pattern_pos);
              uint8_t  fx   = pattern_pos >> D00_EVENT_FX_SHIFT;
              uint16_t fxop = pattern_pos & D00_EFFECT_INSTRUMENT_MASK;

              ch->pattern_pos++; 
              pattern_pos = LE_WORD(&pattern[ch->pattern_pos]);
              
              ch->nextnote = LOBYTE(pattern_pos) & D00_PACKED_DELAY_MASK;

              if(g_version != D00_VERSION_0 ? count < D00_PACKED_EVENT_FX_THRESHOLD : !fx)
              {
                // This packed word contains a note/rest/hold event.
                handle_note_event(c, ch, note, count);
                process_pattern = false;
                process_order = false;
              }
              else if(handle_fx_event(c, ch, fx, fxop))
              {
                process_pattern = false;
                process_order = false;
              }
              else
              {
                // Effects that do not consume the event are followed by a note.
                process_pattern = true;
              }
            }
          }
        }
      }
    }
  }

  // Stop when all channel order sequences have reached their end markers.
  uint8_t trackend = 0;
  for(uint8_t channel = 0; channel < NR_OF_CHANNELS; channel++)
  {
    CHANNEL_DATA *ch = &g_channel_info[channel];
    if(ch->sequence_end)
      trackend++;
  }
  if(trackend == NR_OF_CHANNELS) g_song_end = true;

  return !g_song_end;
}

/* =========================================================
 * Support functions
 * ========================================================= */

/*
 * Writes an OPL register only when its value differs from the last D00 write.
 */
void opl_write(const uint8_t reg, const uint8_t value)
{
  uint8_t valid_mask = 1U << (reg & 7);
  uint8_t *valid_byte = &g_opl_register_valid[reg >> 3];

  if(!(*valid_byte & valid_mask) || g_opl_register_values[reg] != value)
  {
    g_player_interface->write_opl_fm_register(reg, value);
    g_opl_register_values[reg] = value;
    *valid_byte |= valid_mask;
  }
}

/*
 * Advances timer-driven effects (slides, vibrato, special effects, and
 * level pulses) independently of row/event processing.
 */
void update_fx(void)
{  
  // Effect handling (timer dependent)
  for(uint8_t channel = 0; channel < NR_OF_CHANNELS; channel++) 
  {
    CHANNEL_DATA *ch = &g_channel_info[channel];
    uint8_t frequency_dirty = 0;

    if(!ch->order_list && !ch->slide && !ch->vibdepth &&
       ch->spfx == NO_SPFX && ch->levpuls == NO_LEVEL_PULSE)
      continue;

    if(ch->slide)
    {
      ch->slideval += ch->slide;
      frequency_dirty = 1;
    }

    if(ch->vibdepth)
    {
      if(ch->trigger)
        ch->trigger--;
      else
      {
        ch->trigger = ch->vibdepth;
        ch->vibspeed = -ch->vibspeed;
      }

      ch->freq += ch->vibspeed;
      frequency_dirty = 1;
    }

    if(ch->spfx != NO_SPFX)
    {
      if(ch->fxdel)
        ch->fxdel--;
      else 
      {
        // Follow the special-effect chain and load its next instrument state.
        SPFX_DATA *sp = &g_spfx[ch->spfx];
        ch->spfx = LE_WORD(&sp->ptr);
        sp = &g_spfx[ch->spfx];
        ch->fxdel = sp->duration;
        ch->inst = LE_WORD(&sp->instnr) & D00_EFFECT_INSTRUMENT_MASK;
        
        if(sp->modlev != D00_LEVEL_UNCHANGED)
          ch->modvol = sp->modlev;
        
        set_instrument(channel, ch);
        
        uint16_t instnr = LE_WORD(&sp->instnr);
        // The high bit locks the effect note; otherwise transpose it by the
        // channel's current note.
        uint8_t note_mask = (uint8_t)(0U - ((instnr & D00_EFFECT_LOCKED_NOTE_FLAG) == 0));
        uint8_t note = sp->halfnote + (ch->note & note_mask);
        ch->freq = note_table[note];
        frequency_dirty = 1;
      }
      SPFX_DATA *sp = &g_spfx[ch->spfx];
      ch->modvol += sp->modlevadd; 
      ch->modvol &= D00_VOLUME_MAX;
      set_modvolume(channel, ch);
    }

    // Level pulse
    if(ch->levpuls != NO_LEVEL_PULSE)
    {
      if(ch->frameskip)
        ch->frameskip--;
      else 
      {
        INSTRUMENT_DATA *in = &g_inst[ch->inst];
        ch->frameskip = in->timer;
        if(ch->fxdel)
          ch->fxdel--;
        else 
        {
          // Advance the level-pulse chain after its frame and duration delays.
          LEVEL_PULSE_DATA *pulse = &g_level_pulse[ch->levpuls];
          ch->levpuls = pulse->ptr - 1;
          pulse = &g_level_pulse[ch->levpuls];
          ch->fxdel = pulse->duration;
          if(pulse->level != D00_LEVEL_UNCHANGED)
            ch->modvol = pulse->level;
        }
        LEVEL_PULSE_DATA *pulse = &g_level_pulse[ch->levpuls];
        ch->modvol += pulse->voladd;
        ch->modvol &= D00_VOLUME_MAX;
        set_modvolume(channel, ch);
      }
    }

    if(frequency_dirty)
      set_frequency(channel, ch);
  }
}

/*
 * Applies a note, rest, or hold event to one channel. The packed event count
 * also carries note duration and version-specific flags.
 */
void handle_note_event(const uint8_t channel, CHANNEL_DATA *ch, uint8_t note, uint8_t count)
{
  switch(note) 
  {
    case D00_NOTE_REST:
      // REST event
    
    case D00_NOTE_KEY_OFF:
      if(!note || g_version) 
      {
        ch->key = false;
        set_frequency(channel, ch);
      }
    
    case D00_NOTE_HOLD:
      // HOLD event
      if(g_version != D00_VERSION_0)
        ch->rhcount = count;
      ch->nextnote = 0;
      break;

    default:
      // Restart FX
      if(!(ch->fxflag & D00_VIBRATO_FX_FLAG)) ch->vibdepth = 0;
      if(!(ch->fxflag & D00_SLIDE_FX_FLAG)) ch->slideval = ch->slide = 0;

      if(g_version != D00_VERSION_0)
      {
        // Note handling for v1 and above
        if(note > D00_NOTE_LOCKED_FLAG)
        {
          // Locked note (no channel transpose)
          note -= D00_NOTE_LOCKED_FLAG;
        }
        else
        {
          // Unlocked note
          note += ch->transpose;
        }

        // Remember note for SpFX
        ch->note = note;

        if(ch->ispfx != NO_SPFX &&
           count < D00_PACKED_EVENT_DURATION_FLAG)
        {  
            // Start the channel's selected special effect on this note.
          ch->spfx = ch->ispfx;
          SPFX_DATA *sp = &g_spfx[ch->spfx];
          uint16_t instnr = LE_WORD(&sp->instnr);
            // A set high bit means the special-effect half-note is absolute.
            uint8_t note_mask = (uint8_t)(0U - ((instnr & D00_EFFECT_LOCKED_NOTE_FLAG) == 0));
          note = sp->halfnote + (note & note_mask);
          
          ch->inst = LE_WORD(&sp->instnr) & D00_EFFECT_INSTRUMENT_MASK;
          ch->fxdel = sp->duration;
          
          if(sp->modlev != D00_LEVEL_UNCHANGED)
            ch->modvol = sp->modlev;
          else
          {
            INSTRUMENT_DATA *in = &g_inst[ch->inst];
            ch->modvol = in->data[D00_INST_MODULATOR_LEVEL] & D00_VOLUME_MAX;
          }
        }

        if(ch->ilevpuls != NO_LEVEL_PULSE &&
           count < D00_PACKED_EVENT_DURATION_FLAG)
        { 
          // Start the instrument's configured level-pulse envelope.
          ch->levpuls = ch->ilevpuls;
          LEVEL_PULSE_DATA *pulse = &g_level_pulse[ch->levpuls];
          INSTRUMENT_DATA *in = &g_inst[ch->inst];
          ch->fxdel = pulse->duration;
          ch->frameskip = in->timer;
          
          if(pulse->level != D00_LEVEL_UNCHANGED)
            ch->modvol = pulse->level;
          else
            ch->modvol = in->data[D00_INST_MODULATOR_LEVEL] & D00_VOLUME_MAX;
        }

        ch->freq = note_table[note];
        if(count < D00_PACKED_EVENT_DURATION_FLAG)
          play_note(channel, ch);
        else 
        {
          set_frequency(channel, ch);
          count -= D00_PACKED_EVENT_DURATION_FLAG;
        }
        ch->rhcount = count;
    } 
      else 
      {  
        // Note handling for v0
        if(count < D00_PACKED_EVENT_V0_TRANSPOSE_THRESHOLD)
          note += ch->transpose;
        ch->note = note;

        ch->freq = note_table[note];
        if(count == D00_PACKED_EVENT_V0_LEGATO)
          set_frequency(channel, ch);
        else
          play_note(channel, ch);
      }
      break;
  }
}

/*
 * Applies one packed effect to a channel. Returns true when the effect
 * consumes the event without a following note.
 */
bool handle_fx_event(const uint8_t channel, CHANNEL_DATA *ch, uint8_t fx, uint16_t fxop)
{
  uint16_t buf;

  switch(fx) 
  {
    case D00_FX_STOP:
      // Stop the voice and hold it for the effect's requested duration.
      buf = ch->inst;
      ch->inst = 0;
      play_note(channel, ch);
      ch->inst = buf;
      ch->rhcount = fxop;

        // No note follows this event
      return true;

    case D00_FX_VIBRATO:
      // Vibrato
      ch->vibspeed = fxop & D00_PACKED_BYTE_MASK;
      ch->vibdepth = fxop >> D00_VIBRATO_DEPTH_SHIFT;
      ch->trigger = fxop >> D00_EFFECT_TRIGGER_SHIFT;
      ch->fxflag |= D00_VIBRATO_FX_FLAG;
      break;

    case D00_FX_V0_DURATION:
      // V0: Duration
      if(g_version == D00_VERSION_0)
          ch->irhcount = fxop;
      break;

    case D00_FX_VOLUME:
      // New volume level
      ch->vol = fxop & D00_VOLUME_MAX;

      // Apply channel volume
      if(ch->vol + ch->cvol < D00_VOLUME_MAX)
          ch->vol += ch->cvol;
      else
          ch->vol = D00_VOLUME_MAX;
      set_volume(channel, ch);
      break;

    case D00_FX_SET_SPFX:
      // V4: select the special effect to start on a subsequent note.
      if(g_version == D00_VERSION_4)
          ch->ispfx = fxop;
      break;

    case D00_FX_SET_INSTRUMENT:
      // Select an instrument and clear any previously selected special effect.
      ch->ispfx = NO_SPFX;
      ch->spfx = NO_SPFX;
      ch->inst = fxop;
      INSTRUMENT_DATA *in = &g_inst[fxop];
      ch->modvol = in->data[D00_INST_MODULATOR_LEVEL] & D00_VOLUME_MAX;

      // Older versions can associate a level pulse with the instrument.
      if(g_version < D00_VERSION_3 && g_version > D00_VERSION_0 && in->tunelev)
          ch->ilevpuls = in->tunelev - 1;
      else 
      {
          ch->ilevpuls = NO_LEVEL_PULSE;
          ch->levpuls = NO_LEVEL_PULSE;
      }
      break;

    case D00_FX_SLIDE_UP:
      // Slide up
      ch->slide = fxop;
      ch->fxflag |= D00_SLIDE_FX_FLAG;
      break;

    case D00_FX_SLIDE_DOWN:
      // Slide down
      ch->slide = -fxop;
      ch->fxflag |= D00_SLIDE_FX_FLAG;
      break;
  }

  return false;
}

/*
 * Scales an OPL level by channel volume using integer arithmetic.
 * Both inputs are in the 0..63 range.
 */
static uint8_t scale_level(const uint8_t level, const uint8_t vol)
{
  uint16_t y = (uint16_t)(D00_VOLUME_MAX - level) *
      (D00_VOLUME_MAX - vol) + (D00_VOLUME_MAX - 1);
  return D00_VOLUME_MAX - ((y + (y >> 6) + 1) >> 6);
}

/*
 * Updates the modulator level, including instrument scaling and channel volume.
 */
void set_modvolume(const uint8_t channel, CHANNEL_DATA *ch)
{
  uint8_t  op = OPL_OPERATOR_OFFSET[channel];
  INSTRUMENT_DATA *in = &g_inst[ch->inst];

  if(in->data[D00_INST_FEEDBACK_CONNECTION] & D00_INSTRUMENT_SCALE_BY_CHANNEL_VOLUME)
    opl_write(OPL_REG_KSL_LEVEL + op,
        scale_level(ch->modvol, ch->vol) +
        (in->data[D00_INST_MODULATOR_LEVEL] & OPL_KSL_MASK));
  else
    opl_write(OPL_REG_KSL_LEVEL + op,
        ch->modvol +
        (in->data[D00_INST_MODULATOR_LEVEL] & OPL_KSL_MASK));
}

/*
 * Writes carrier and modulator levels for a channel using its current volume.
 */
void set_volume(const uint8_t channel, CHANNEL_DATA *ch)
{
  uint8_t  op = OPL_OPERATOR_OFFSET[channel];
  INSTRUMENT_DATA *in = &g_inst[ch->inst];

  opl_write(OPL_REG_KSL_LEVEL + 3 + op,
      scale_level(in->data[D00_INST_CARRIER_LEVEL] & D00_VOLUME_MAX, ch->vol) +
      (in->data[D00_INST_CARRIER_LEVEL] & OPL_KSL_MASK));

  if(in->data[D00_INST_FEEDBACK_CONNECTION] & D00_INSTRUMENT_SCALE_BY_CHANNEL_VOLUME)
    opl_write(OPL_REG_KSL_LEVEL + op,
        scale_level(ch->modvol, ch->vol) +
        (in->data[D00_INST_MODULATOR_LEVEL] & OPL_KSL_MASK));
  else
    opl_write(OPL_REG_KSL_LEVEL + op,
        ch->modvol +
        (in->data[D00_INST_MODULATOR_LEVEL] & OPL_KSL_MASK));
}

/*
 * Writes the channel's current OPL frequency and key-on state.
 */
void set_frequency(const uint8_t channel, CHANNEL_DATA *ch)
{
  uint16_t freq = ch->freq;

  // V4 applies instrument finetune before the active pitch slide.
  if(g_version == D00_VERSION_4)
  {
    INSTRUMENT_DATA *in = &g_inst[ch->inst];
    freq += in->tunelev;
  }

  freq += ch->slideval;
  opl_write(OPL_REG_FNUM_LOW + channel,
                                             freq & D00_FREQUENCY_LOW_MASK);

  if(ch->key)
    opl_write(OPL_REG_KEYON_BLOCK + channel,
        ((freq >> 8) & D00_FREQUENCY_HIGH_MASK) | D00_KEY_ON_FLAG);
  else
    opl_write(OPL_REG_KEYON_BLOCK + channel,
                                               (freq >> 8) & D00_FREQUENCY_HIGH_MASK);
}

/*
 * Programs an OPL channel with the selected instrument's operator parameters.
 */
void set_instrument(const uint8_t channel, CHANNEL_DATA *ch)
{
  uint8_t  op = OPL_OPERATOR_OFFSET[channel];
  INSTRUMENT_DATA *in = &g_inst[ch->inst];

  /* Map the module's instrument fields to the OPL operator registers. */
  opl_write(OPL_REG_ATTACK_DECAY + 3 + op,
      in->data[D00_INST_CARRIER_ATTACK]);
  opl_write(OPL_REG_SUSTAIN_RELEASE + 3 + op,
      in->data[D00_INST_CARRIER_SUSTAIN_RELEASE]);
  opl_write(OPL_REG_AM_VIB + 3 + op,
      in->data[D00_INST_MODULATOR_ATTACK]);
  opl_write(OPL_REG_WAVE_SELECT + 3 + op,
      in->data[D00_INST_CARRIER_WAVEFORM]);
  opl_write(OPL_REG_ATTACK_DECAY + op,
      in->data[D00_INST_MODULATOR_ATTACK_DECAY]);
  opl_write(OPL_REG_SUSTAIN_RELEASE + op,
      in->data[D00_INST_MODULATOR_RELEASE]);
  opl_write(OPL_REG_AM_VIB + op,
      in->data[D00_INST_MODULATOR_CHARACTERISTIC]);
  opl_write(OPL_REG_WAVE_SELECT + op,
      in->data[D00_INST_MODULATOR_WAVEFORM]);
  
  if(g_version != D00_VERSION_0)
    opl_write(OPL_REG_FEEDBACK_CONNECTION + channel,
        in->data[D00_INST_FEEDBACK_CONNECTION]);
  else
    opl_write(OPL_REG_FEEDBACK_CONNECTION + channel,
        (in->data[D00_INST_FEEDBACK_CONNECTION] << D00_FEEDBACK_LEGACY_SHIFT) +
        (in->tunelev & D00_TUNELEV_FEEDBACK_MASK));
}

/*
 * Stops the previous note, programs the current instrument, and keys on the
 * channel with its current pitch and volume.
 */
void play_note(const uint8_t channel, CHANNEL_DATA *ch)
{
  // Stop the old note before changing its instrument and frequency.
  opl_write(OPL_REG_KEYON_BLOCK + channel, 0);

  set_instrument(channel, ch);
  ch->key = true;
  set_frequency(channel, ch);
  set_volume(channel, ch);
}
