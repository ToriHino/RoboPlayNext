#include <string.h>

#include "dos2_functions.h"
#include "../../framework_path/include/framework_path.h"

#include "../include/config.h"

#pragma codeseg CODE_PAGE_1
#pragma constseg CODE_PAGE_1

#define CFG_FILENAME "ROBOPLAY.INI"
#define CFG_MAX_SIZE 512            /* bytes of INI that are read; the rest is ignored */

/* Scratch buffer in the free area at 0xC000-0xCFFF; only used during config_load() */
static __at(0xC000) char cfg_buf[CFG_MAX_SIZE + 1];

rp_config_t g_config;

/* ---- helpers ---------------------------------------------------- */

static char to_lower(char c)
{
  return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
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
  while (*s == ' ' || *s == '\t') s++;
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
  bool neg = false;
  int16_t n = 0;

  if (*v == '-')      { neg = true; v++; }
  else if (*v == '+') { v++; }

  while (*v >= '0' && *v <= '9' && n < 1000)
    n = (int16_t)(n * 10 + (*v++ - '0'));

  if (neg) n = -n;
  if (n < min) n = min;
  if (n > max) n = max;
  return (int8_t)n;
}

/* ---- key dispatch ----------------------------------------------- */

static void apply(const char *section, const char *key, const char *val)
{
  (void)section;

  if (str_ieq(key, "ConvertToStereo"))
    g_config.convert_to_stereo = parse_bool(val);
  else if (str_ieq(key, "StereoDetune"))
    g_config.stereo_detune = parse_int8(val, -32, 32);
  else if (str_ieq(key, "PercussionToWave"))
    g_config.percussion_to_wave = parse_bool(val);
  else if(str_ieq(key, "ExternalMIDI"))
    g_config.external_midi = parse_bool(val);

  /* add new keys here */
}

static void parse_line(char *line, char *section)
{
  char *p = trim(line);
  char *eq;

  if (*p == '\0' || *p == ';' || *p == '#')
    return;

  if (*p == '[')
  {
    char *close = strchr(p, ']');
    if (close)
    {
      *close = '\0';
      strncpy(section, p + 1, 31);
      section[31] = '\0';
    }
    return;
  }

  eq = strchr(p, '=');
  if (!eq) return;
  *eq = '\0';
  apply(section, trim(p), trim(eq + 1));
}

static void parse_buffer(char *s)
{
  char section[32];
  char *line, *nl;

  section[0] = '\0';
  while (*s)
  {
    line = s;
    nl = strchr(s, '\n');
    if (nl) { *nl = '\0'; s = nl + 1; }
    else    { s += strlen(s); }
    parse_line(line, section);
  }
}

/* ---- public API ------------------------------------------------- */

void config_defaults(void)
{
  g_config.convert_to_stereo = false;
  g_config.stereo_detune = 0;
  g_config.percussion_to_wave = false;
  g_config.external_midi = false;
}

bool config_load(void)
{
  char path[DOS2_MAX_PATH_SIZE];

  config_defaults();

  if (!framework_path_build(path, NULL, CFG_FILENAME))
    return false;

  if (dos2_open(O_RDONLY, path) != _OK)
    return false;

  uint16_t n = 0;
  uint8_t err = dos2_read((uint8_t *)cfg_buf, CFG_MAX_SIZE, &n);
  dos2_close();

  /* _EOF just means the file was shorter than CFG_MAX_SIZE */
  if (err != _OK && err != _EOF)
    return false;

  cfg_buf[n] = 0x1A;
  char *p = cfg_buf;
  while (*p != 0x1A)
      p++;
  *p = '\0';
  parse_buffer(cfg_buf);

  return true;
}