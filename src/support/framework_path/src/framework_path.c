#pragma codeseg CODE_PAGE_1

#include <string.h>

#include "dos2_functions.h"
#include "../include/framework_path.h"

bool framework_path_build(char *out, const char *subdir, const char *name)
{
  uint8_t  dir_len;
  uint16_t total;

  if (!out || !name)
  {
    return false;
  }

  out[0] = '\0';
  if (dos2_get_env("PROGRAM", out, DOS2_MAX_PATH_SIZE) != _OK)
  {
    out[0] = '\0';
  }
  out[DOS2_MAX_PATH_SIZE - 1] = '\0';

  // Strip the executable's file name, keeping "A:\DIR\" (or "" if none)
  dir_len = (uint8_t) strlen(out);
  while (dir_len > 0 && out[dir_len - 1] != '\\' && out[dir_len - 1] != ':')
  {
    dir_len--;
  }
  out[dir_len] = '\0';

  total = (uint16_t) dir_len + strlen(name) + 1;
  if (subdir)
  {
    total += strlen(subdir);
  }
  if (total > DOS2_MAX_PATH_SIZE)
  {
    return false;
  }

  if (subdir)
  {
    strcat(out, subdir);
  }
  strcat(out, name);
  return true;
}