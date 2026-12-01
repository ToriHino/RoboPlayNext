/*
 * Player interface
 *
 * Defines the interface that all music players use to connect to the main application
 */

#ifndef __PLAYER_INTERFACE_H
#define __PLAYER_INTERFACE_H

#include <stdbool.h>
#include <stdint.h>

#define PLAYER_BASE_ADDRESS 0x4000
#define MAX_PLAYER_SIZE     0x4000
#define PLAYER_BASE         ((uint8_t *)PLAYER_BASE_ADDRESS)

#define SONG_BASE_ADDRESS   0x8000
#define SONG_DATA_SIZE      0x4000
#define SONG_BASE           ((uint8_t *)SONG_BASE_ADDRESS)

// ASCII signature at offset 0 of every RoboPlay player binary
#define PLAYER_SIGNATURE "ROBOPLAYER"

// List of supported types of audio 
typedef enum
{
  AUDIO_TYPE_ADPCM,
  AUDIO_TYPE_MIDI,
  AUDIO_TYPE_OPL1,
  AUDIO_TYPE_OPL2,
  AUDIO_TYPE_OPL2_DUAL,
  AUDIO_TYPE_OPL3,
  AUDIO_TYPE_OPL4_FM,
  AUDIO_TYPE_OPL4_WAVE,
  AUDIO_TYPE_OPLL,
  AUDIO_TYPE_OPM,
  AUDIO_TYPE_PSG,
  AUDIO_TYPE_PSG_DUAL,
  AUDIO_TYPE_SAA1099,
  AUDIO_TYPE_SCC,
  AUDIO_TYPE_SID,
  AUDIO_TYPE_SID_DUAL /* SID with a second 3-voice bank */
} AUDIO_TYPE;

// Used for file navigation
typedef enum
{
  FILE_SEEK_START,
  FILE_SEEK_CURRENT,
  FILE_SEEK_END
} FILE_SEEK;

// The interface itself
typedef struct
{
  /* -------------------------------------------------------------------------
   * Player identification and version
   * ---------------------------------------------------------------------- */
  const char signature[10]; // Always "ROBOPLAYER" in ASCII
  const uint8_t major_version;
  const uint8_t minor_version;

  /* -------------------------------------------------------------------------
   * Song and player information — implemented by the player
   * ---------------------------------------------------------------------- */

  /*
   * Get descriptive information about the loaded player
   */
  const char *get_player_info(void);

  /*
   * Get the song tile of current loaded song. When the music format does not
   * support meta data this will return a '-' string.
   */
  const char *get_song_title(void);

  /*
   * Get the song author of current loaded song. When the music format does not
   * support meta data this will return a '-' string.
   */
  const char *get_song_author(void);

  /*
   * Get additional description of the song currently loaded. When the music format does not
   * support meta data, the player can fill in additional data or returns a '-' string.
   */
  const char *get_song_description(void);

  /*
   * Returns the number of subsongs
   */
  uint8_t get_subsongs(void);

  /*
   * Get the playback refresh rate required by the player.
   * Returns the refresh rate in Hz (e.g. 50.0 for PAL, 60.0 for NTSC).
   */
  float (*get_refresh_rate)(void);

  /* -------------------------------------------------------------------------
   * Core playback — implemented by the player
   * ---------------------------------------------------------------------- */

  /*
   * Loads a music file from disk and prepares the player for playback.
   *
   * The player must use the open / read / seek / close framework
   * callbacks to access the file rather than performing direct I/O.
   */
  bool (*load)(const char* const file_name);

  /*
   * Rewinds the player to the start of the specified subsong.
   *
   * Must be called after load and before the first update, and may be
   * called at any time to restart or switch subsongs.
   */
  void (*rewind)(const uint8_t subsong);

  /*
   * Advances song playback by one tick.
   *
   * Called periodically by the framework at the set refresh rate.
   *
   * Returns true while the song is still playing, false when playback
   * has ended and the song should be considered finished.
   */
  bool (*update)(void);

  /* -------------------------------------------------------------------------
   * Audio support — RoboPlay framework callbacks
   * ---------------------------------------------------------------------- */
  
  /*
   * Used by players to indicate which audio type(s) they use
   */
   void (*use_audio_type)(const AUDIO_TYPE type);

  /* -------------------------------------------------------------------------
   * Timing control — RoboPlay framework callbacks
   * ---------------------------------------------------------------------- */

   /*
    * Used by players to indicate a request to read the new refresh rate
    */
  void (*update_refresh_rate)(void);
  
  /* -------------------------------------------------------------------------
   * File I/O — RoboPlay framework callbacks
   * ---------------------------------------------------------------------- */

  /*
   * Checks whether a file exists
   */
  bool (*file_exists)(const char * const file_name);

  /*
   * Opens a file for reading.
   *
   * Only one file may be open at a time. The player must call close before
   * opening another file.
   */
  void (*file_open)(const char * const file_name);

  /*
   * Opens a file for reading that is part of the RoboPlay framework.
   *
   * This is used by players that need to access files which are distributed 
   * with the framework, e.g. instrument banks or sample data. 
   */
  void (*file_open_from_framework)(const char * const filename);

  /*
   * Closes the currently open file.
   */
  void (*file_close)(void);

  /*
   * Repositions the read cursor within the open file.
   */
  uint32_t (*file_seek)(const int32_t offset, const FILE_SEEK whence);

  /*
   * Reads a number of bytes from the currently open file.
   */
  uint16_t (*file_read)(void * const destination, const uint16_t length);

  /*
   * Reads bytes in to the active segment from the currently open file.
   */
  uint16_t (*file_read_to_segment)(uint16_t offset, const uint16_t length);

  /* -------------------------------------------------------------------------
   * Stream handling — RoboPlay framework callbacks
   * ---------------------------------------------------------------------- */

   /*
   * Reads bytes to a memory stream from the currently open file.
   * 
   * The player can use this read sequentially from the file to a memory stream. The data
   * will become accesible as a stream of bytes in memory, hiding the underlying mechanism
   * used by the framework to cache and access the data.
   */
  bool (*stream_read_from_file)(const uint32_t length);

  /*
   * Seek to a specific location in the byte stream
   */
  void (*stream_seek)(uint32_t position);

  /*
   * Read a byte from the stream at current location, location advances to next
   */
  uint8_t (*stream_read_u8)(void);

  /*
   * Read two byte from the stream at current location, location advances to next
   */
  uint16_t (*stream_read_u16)(void);

  /*
   * Peek byte from the stream at current location, location remains unchanged
   */
  uint8_t (*stream_peek_u8)(void);

  /*
   * Peek two bytes from the stream at current location, location remains unchanged
   */
  uint16_t (*stream_peek_u16)(void);

  /*
   * Returns true once the stream has been read past its actual end,
   * i.e. stream_read_u8()/stream_read_u16() would return synthetic
   * zero bytes rather than real file data from this point on.
   */
  bool (*stream_at_end)(void);

  /* -------------------------------------------------------------------------
   * Direct memory handling — RoboPlay framework callbacks
   * ---------------------------------------------------------------------- */

  /*
   * Return the index of the initially available 16KB song segment.
   * This page is reserved by the host and is not allocated by this call.
   */
  uint8_t (*memory_get_initial_segment)(void);

  /*
   * Allocate an additional 16KB memory segment and return its index.
   */
  uint8_t (*memory_allocate_segment)(void);

  /*
   * Activate a previous allocated memory segment.
   */
  void (*memory_activate_segment)(const uint8_t index);

  /* -------------------------------------------------------------------------
   * OPL FM chip support (OPL1 / OPL2 / DUAL_OPL2 / OPL3 / OPL4)
   * ---------------------------------------------------------------------- */

  /*
   * Writes a value to an OPL FM register (register array 0).
   */
  void (*write_opl_fm_register)(const uint8_t reg, const uint8_t value);

  /*
   * Reads a value from an OPL FM register (register array_0).
   */
  uint8_t (*read_opl_fm_register)(const uint8_t reg);

  /*
   * Writes a value to an OPL FM register (register_array 1).
   *
   * Used for OPL chips that expose a second register array.
   */
  void (*write_opl_fm_register_1)(const uint8_t reg, const uint8_t value);

  /*
   * Reads a value from an OPL FM register (register array 1).
   *
   * Used for OPL chips that expose a second register array.
   */
  uint8_t (*read_opl_fm_register_1)(const uint8_t reg);

  /*
   * Reads the OPL status register.
   * Current value of the OPL status byte (busy / IRQ flags).
   */
  uint8_t (*read_opl_status)(void);

  /* -------------------------------------------------------------------------
   * OPL Wave (sample) support — OPL4 (Yamaha YMF278)
   * ---------------------------------------------------------------------- */

  /*
   * Writes a value to an OPL Wave register.
   */
  void (*write_opl_wave_register)(const uint8_t reg, const uint8_t value);

  /*
   * Reads a value from an OPL Wave register.
   */
  uint8_t (*read_opl_wave_register)(const uint8_t reg);

  /*
   * Write sample data to the OPL4 sample memory.
   */
  void (*write_opl_wave_data)(const uint8_t* const data, const uint16_t size);

  /*
   * Blocks until the OPL4 wave upload is complete.
   *
   * Must be called after the final write_opl_wave_data to ensure all data
   * has been latched by the chip before playback begins.
   */
  void (*wait_for_opl_wave_load)(void);

  /* -------------------------------------------------------------------------
   * OPLL FM chip support
   * ---------------------------------------------------------------------- */

  /*
   * Writes a value to an OPLL FM register.
   */
  void (*write_opll_fm_register)(const uint8_t reg, const uint8_t value);

  /* -------------------------------------------------------------------------
   * ADPCM support
   * ---------------------------------------------------------------------- */

  /*
   * Writes an ADPCM control/data register.
   */
  void (*write_adpcm_register)(const uint8_t reg, const uint8_t value);

  /*
   * Writes ADPCM sample data.
   */
  void (*write_adpcm_data)(const uint8_t* const data, const uint16_t size);

  /*
   * List of start/stop addresses for each ADPCM sample
   */
  void (*set_adpcm_sample_table)(const uint16_t *start_stop, uint8_t count);


  /* -------------------------------------------------------------------------
   * MIDI support
   * ---------------------------------------------------------------------- */

  /*
   * Sends one MIDI byte.
   */
  void (*send_midi_data_1)(const uint8_t data);

  /*
   * Sends two MIDI bytes.
   */
  void (*send_midi_data_2)(const uint8_t data_1, const uint8_t data_2);

  /*
   * Sends three MIDI bytes.
   */
  void (*send_midi_data_3)(const uint8_t data_1, const uint8_t data_2, const uint8_t data_3);

  /* -------------------------------------------------------------------------
   * OPM support
   * ---------------------------------------------------------------------- */

  /*
   * Writes a value to an OPM register.
   */
  void (*write_opm_register)(const uint8_t reg, const uint8_t value);

  /*
   * Reads the OPM status register.
   */
  uint8_t (*read_opm_status)(void);

  /* -------------------------------------------------------------------------
   * PSG support
   * ---------------------------------------------------------------------- */

  /*
   * Writes a value to PSG register array 0.
   */
  void (*write_psg_register)(const uint8_t reg, const uint8_t value);

  /*
   * Reads a value from PSG register array 0.
   */
  uint8_t (*read_psg_register)(const uint8_t reg);

  /*
   * Writes a value to PSG register array 1 (second PSG).
   */
  void (*write_psg_register_1)(const uint8_t reg, const uint8_t value);

  /*
   * Reads a value from PSG register array 1 (second PSG).
   */
  uint8_t (*read_psg_register_1)(const uint8_t reg);

  /* -------------------------------------------------------------------------
   * SAA1099 support
   * ---------------------------------------------------------------------- */

  /*
   * Writes a value to an SAA1099 register.
   */
  void (*write_saa1099_register)(const uint8_t reg, const uint8_t value);

  /*
   * Reads a value from an SAA1099 register.
   */
  uint8_t (*read_saa1099_register)(const uint8_t reg);

  /* -------------------------------------------------------------------------
   * SCC support
   * ---------------------------------------------------------------------- */

  /*
   * Writes a value to an SCC register.
   */
  void (*write_scc_register)(const uint8_t reg, const uint8_t value);

  /*
   * Sets the SCC waveform for a channel.
   */
  void (*set_scc_waveform)(const uint8_t channel, const uint8_t* waveform);

  /*
   * Sets the SCC frequency for a channel.
   */
  void (*set_scc_frequency)(const uint8_t channel, const uint16_t frequency);

  /*
   * Sets the SCC volume for a channel.
   */
  void (*set_scc_volume)(const uint8_t channel, const uint8_t volume);

  /* -------------------------------------------------------------------------
   * SID support
   * ---------------------------------------------------------------------- */

  /*
   * Writes a value to a SID register.
   */
  void (*write_sid_register)(const uint8_t reg, const uint8_t value);

  /*
   * Reads a value from a SID register.
   */
  uint8_t (*read_sid_register)(const uint8_t reg);

  /*
  * Optional lyric / status message support.
  * Player calls this with a null-terminated string the host should
  * display in the status/message area.  Pass NULL to clear it.
  */
  void (*set_message)(const char *text);
} PLAYER_INTERFACE;

// Global entry point for the interface
static PLAYER_INTERFACE * const g_player_interface = (PLAYER_INTERFACE *)PLAYER_BASE_ADDRESS;

// Convenience macro's
#define OPL_1_WRITE(reg, val)  g_player_interface->write_opl_fm_register((reg), (val))
#define OPL_2_WRITE(reg, val)  g_player_interface->write_opl_fm_register_1((reg), (val))
#define OPL_WAVE_WRITE(reg, val) g_player_interface->write_opl_wave_register((reg), (val))
#define ADPCM_WRITE(reg, val)  g_player_interface->write_adpcm_register((reg), (val))
#define OPM_WRITE(reg, val)    g_player_interface->write_opm_register((reg), (val))
#define SCC_WRITE(reg, val)    g_player_interface->write_scc_register((reg), (val))
#define PSG_1_WRITE(reg, val)  g_player_interface->write_psg_register((reg), (val))
#define PSG_2_WRITE(reg, val)  g_player_interface->write_psg_register_1((reg), (val))
#define OPLL_WRITE(reg, val)   g_player_interface->write_opll_fm_register((reg), (val))

#endif /* __PLAYER_INTERFACE_H */