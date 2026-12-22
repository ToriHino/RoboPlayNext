#pragma codeseg CODE_PAGE_1

#include "dos2_functions.h"
#include "player_host_format_detect.h"

bool mus_is_sidplayer(const char *const song_name)
{
  if (dos2_open(O_RDONLY, song_name) != _OK) return false;

  uint8_t  header[8];
  uint16_t bytes_read;

  if (dos2_read(header, 8, &bytes_read) != _OK || bytes_read < 8)
  {
    dos2_close();
    return false;
  }

  for (uint8_t i = 0; i < 3; i++)
  {
    uint16_t length = header[2 + i * 2] | ((uint16_t) header[3 + i * 2] << 8);

    if (length < 2 || (length & 1))
    {
      dos2_close();
      return false;
    }

    /* Skip length-2 bytes */
    uint16_t remaining = length - 2;
    while (remaining)
    {
      uint8_t  dummy[64];
      uint16_t chunk = (remaining > 64) ? 64 : remaining;
      if (dos2_read(dummy, chunk, &bytes_read) != _OK || bytes_read != chunk)
      {
        dos2_close();
        return false;
      }
      remaining -= chunk;
    }

    uint8_t marker[2];
    if (dos2_read(marker, 2, &bytes_read) != _OK || bytes_read < 2 || marker[0] != 0x01 ||
        marker[1] != 0x4F)
    {
      dos2_close();
      return false;
    }
  }

  dos2_close();
  return true;
}