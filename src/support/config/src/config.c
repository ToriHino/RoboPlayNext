#include <string.h>

#include "dos2_functions.h"
#include "../../framework_path/include/framework_path.h"

#include "../include/config.h"

#pragma codeseg CODE_PAGE_1
#pragma constseg CODE_PAGE_1

#define CFG_FILENAME "ROBOPLAY.INI"
#define CFG_MAX_SIZE 1024 /* bytes of INI that are read; the rest is ignored */

/* Scratch buffer in the free area at 0xC000-0xCFFF; only used during config_load() */
static __at(0xC000) char cfg_buf[CFG_MAX_SIZE + 1];

rp_config_t g_config;

/* ---- helpers ---------------------------------------------------- */

static char to_lower(char c)
{
  return (c >= 'A' && c <= 'Z') ? (char) (c + 32) : c;
}

static bool str_ieq(const char *a, const char *b)
{
  while (*a && *b)
  {
    if (to_lower(*a++) != to_lower(*b++)) return false;
  }
  return *a == *b;
}

static char *trim(char *s)
{
  char *end;
  while (*s == ' ' || *s == '\t')
    s++;
  end = s + strlen(s);
  while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r'))
    *--end = '\0';
  return s;
}

static bool parse_bool(const char *v)
{
  char c = to_lower(v[0]);
  return c == '1' || c == 't' || c == 'y' || str_ieq(v, "on");
}

static int8_t parse_int8(const char *v, int8_t min, int8_t max)
{
  bool    neg = false;
  int16_t n   = 0;

  if (*v == '-')
  {
    neg = true;
    v++;
  }
  else if (*v == '+')
  {
    v++;
  }

  while (*v >= '0' && *v <= '9' && n < 1000)
    n = (int16_t) (n * 10 + (*v++ - '0'));

  if (neg) n = -n;
  if (n < min) n = min;
  if (n > max) n = max;
  return (int8_t) n;
}

static bool add_extension_mapping(const char *extension, const char *player)
{
  uint8_t i;
  uint8_t count            = g_config.extension_mapping_count;
  size_t  extension_length = strlen(extension);
  size_t  player_length    = strlen(player);

  if (extension_length == 0 || player_length == 0 ||
      extension_length >= CONFIG_EXTENSION_NAME_SIZE || player_length >= CONFIG_EXTENSION_NAME_SIZE)
    return false;

  for (i = 0; i < count; i++)
  {
    if (str_ieq(g_config.extension_mappings[i].extension, extension)) break;
  }

  if (i == count)
  {
    if (count >= CONFIG_MAX_EXTENSION_MAPPINGS) return false;
    g_config.extension_mapping_count++;
  }

  for (uint8_t j = 0; j < extension_length; j++)
    g_config.extension_mappings[i].extension[j] =
        (extension[j] >= 'a' && extension[j] <= 'z') ? (char) (extension[j] - 32) : extension[j];
  g_config.extension_mappings[i].extension[extension_length] = '\0';

  for (uint8_t j = 0; j < player_length; j++)
    g_config.extension_mappings[i].player[j] =
        (player[j] >= 'a' && player[j] <= 'z') ? (char) (player[j] - 32) : player[j];
  g_config.extension_mappings[i].player[player_length] = '\0';

  return true;
}

static bool add_known_extension(const char *extension)
{
  uint8_t i;
  size_t  extension_length = strlen(extension);

  if (extension_length == 0 || extension_length >= CONFIG_EXTENSION_NAME_SIZE) return false;

  for (i = 0; i < g_config.known_extension_count; i++)
  {
    if (str_ieq(g_config.known_extensions[i], extension)) return true;
  }

  if (g_config.known_extension_count >= CONFIG_MAX_KNOWN_EXTENSIONS) return false;

  for (i = 0; i < extension_length; i++)
    g_config.known_extensions[g_config.known_extension_count][i] =
        (extension[i] >= 'a' && extension[i] <= 'z') ? (char) (extension[i] - 32) : extension[i];
  g_config.known_extensions[g_config.known_extension_count][extension_length] = '\0';
  g_config.known_extension_count++;

  return true;
}

/* ---- key dispatch ----------------------------------------------- */

static bool apply(const char *section, const char *key, const char *val)
{
  if (str_ieq(section, "ExtensionMappings")) return add_extension_mapping(key, val);
  if (str_ieq(section, "KnownExtensions")) return add_known_extension(key);

  if (str_ieq(key, "ConvertToStereo"))
    g_config.convert_to_stereo = parse_bool(val);
  else if (str_ieq(key, "StereoDetune"))
    g_config.stereo_detune = parse_int8(val, -32, 32);
  else if (str_ieq(key, "PercussionToWave"))
    g_config.percussion_to_wave = parse_bool(val);
  else if (str_ieq(key, "ExternalMIDI"))
    g_config.external_midi = parse_bool(val);
  else if (str_ieq(key, "PreferExternalOPLL"))
    g_config.prefer_external_opll = parse_bool(val);
  else if (str_ieq(key, "DisableVisualizer"))
    g_config.disable_visualizer = parse_bool(val);
  else if (str_ieq(key, "StartupDrive"))
  {
    char drive = to_lower(val[0]);
    if (val[0] == '\0')
      g_config.startup_drive = '\0';
    else if (val[1] != '\0' || drive < 'a' || drive > 'p')
      return false;
    else
      g_config.startup_drive = (char) (drive - 32);
  }
  else if (str_ieq(key, "StartupFolder"))
  {
    size_t length = strlen(val);
    if (length >= sizeof(g_config.startup_folder)) return false;
    memcpy(g_config.startup_folder, val, length + 1);
  }
  else if (str_ieq(key, "HideKnownExtension"))
    g_config.hide_known_extension = parse_bool(val);
  else if (str_ieq(key, "PlaceOPL1"))
  {
    if (str_ieq(val, "Left"))
      g_config.place_opl1 = CONFIG_PLACE_OPL1_LEFT;
    else if (str_ieq(val, "Right"))
      g_config.place_opl1 = CONFIG_PLACE_OPL1_RIGHT;
    else
      g_config.place_opl1 = CONFIG_PLACE_OPL1_DEFAULT;
  }

  /* add new keys here */
  return true;
}

static bool parse_line(char *line, char *section)
{
  char *p = trim(line);
  char *eq;

  if (*p == '\0' || *p == ';' || *p == '#') return true;

  if (*p == '[')
  {
    char *close = strchr(p, ']');
    if (close)
    {
      *close = '\0';
      strncpy(section, p + 1, 31);
      section[31] = '\0';
    }
    return true;
  }

  eq = strchr(p, '=');
  if (!eq) return true;
  *eq = '\0';
  return apply(section, trim(p), trim(eq + 1));
}

static bool parse_buffer(char *s)
{
  char  section[32];
  char *line, *nl;

  section[0] = '\0';
  while (*s)
  {
    line = s;
    nl   = strchr(s, '\n');
    if (nl)
    {
      *nl = '\0';
      s   = nl + 1;
    }
    else
    {
      s += strlen(s);
    }
    if (!parse_line(line, section)) return false;
  }
  return true;
}

/* ---- public API ------------------------------------------------- */

void config_defaults(void)
{
  g_config.convert_to_stereo       = false;
  g_config.stereo_detune           = 0;
  g_config.percussion_to_wave      = false;
  g_config.external_midi           = false;
  g_config.prefer_external_opll    = false;
  g_config.disable_visualizer      = false;
  g_config.startup_drive           = '\0';
  g_config.startup_folder[0]       = '\0';
  g_config.hide_known_extension    = false;
  g_config.place_opl1              = CONFIG_PLACE_OPL1_DEFAULT;
  g_config.extension_mapping_count = 0;
  g_config.known_extension_count   = 0;
}

bool config_load(void)
{
  char path[DOS2_MAX_PATH_SIZE];

  config_defaults();

  if (!framework_path_build(path, NULL, CFG_FILENAME)) return false;

  if (dos2_open(O_RDONLY, path) != _OK) return false;

  uint16_t n   = 0;
  uint8_t  err = dos2_read((uint8_t *) cfg_buf, CFG_MAX_SIZE, &n);
  dos2_close();

  /* _EOF just means the file was shorter than CFG_MAX_SIZE */
  if (err != _OK && err != _EOF) return false;

  cfg_buf[n] = 0x1A;
  char *p    = cfg_buf;
  while (*p != 0x1A)
    p++;
  *p = '\0';
  if (!parse_buffer(cfg_buf))
  {
    config_defaults();
    return false;
  }

  return true;
}

const char *config_find_extension_player(const char *extension)
{
  for (uint8_t i = 0; i < g_config.extension_mapping_count; i++)
  {
    if (str_ieq(g_config.extension_mappings[i].extension, extension))
      return g_config.extension_mappings[i].player;
  }
  return 0;
}

bool config_is_known_extension(const char *extension)
{
  for (uint8_t i = 0; i < g_config.known_extension_count; i++)
  {
    if (str_ieq(g_config.known_extensions[i], extension)) return true;
  }
  return false;
}