#ifndef __DOS2_FUNCTIONS_H
#define __DOS2_FUNCTIONS_H

/*==============================================================================
 * dos2_functions.h  —  MSX-DOS 2.x function support
 *
 * By RoboSoft (c) 2026.  Released under the MIT License.
 * 
 * Target  : MSX-DOS 2.x
 * Compiler: SDCC 4.2+  with default __sdcccall(1) calling convention
 *           (first introduced in SDCC 4.1.12)
 *
 * Usage:
 *   #include "dos2_functions.h"
 *
 *   Assemble the companion file and link:
 *     sdasz80 -o dos2_functions.rel dos2_functions.s
 *     sdcc -mz80 main.c dos2__file.rel -o main.ihx
 *
 * ---------------------------------------------------------------------------
 * __sdcccall(1) register assignments:
 *
 *   Signature                  Arg registers    Notes
 *   ─────────────────────────  ───────────────  ────────────────────────────
 *   f(uint8_t)                 A
 *   f(uint16_t)                HL
 *   f(uint8_t,  uint8_t)       A, L
 *   f(uint16_t, uint16_t)      HL, DE
 *   f(uint8_t,  uint16_t)      A, DE            8-bit first → both in regs
 *   f(uint16_t, uint8_t)       HL, stack (!)    8-bit second → pushed!
 *
 *   return uint8_t             A
 *   return uint16_t            DE
 *   return uint32_t            HL, DE
 * ---------------------------------------------------------------------------
 *============================================================================*/

#include <stdint.h>

/* MSX-DOS 2 limits a complete pathname to 63 characters, plus the NUL. */
#define DOS2_MAX_PATH_SIZE 64

/* ------------------------------------------------------------------ */
/* File infoblock type                                                */
/* ------------------------------------------------------------------ */
typedef union 
{
  uint16_t raw;
  struct 
  {
    unsigned hours:        5;
    unsigned minutes_up:   3;
    unsigned minutes_down: 3;
    unsigned seconds:      5;
  } time;
} timePacked_t;

typedef union 
{
  uint16_t raw;
  struct 
  {
    unsigned year:       7;
    unsigned month_up:   1;
    unsigned month_down: 3;
    unsigned day:        5;
  } date;
} datePacked_t;

typedef struct 
{
  uint8_t      magic;         // [1]   0 - Always 0xFF
  char         filename[13];  // [13]  1 - Filename as an ASCIIZ string
  uint8_t      attribs;       // [1]  14 - File attributes byte
  timePacked_t modifTime;     // [2]  15 - Time of last modification
  datePacked_t modifDate;     // [2]  17 - Date of last modification
  uint16_t     startcluster;  // [2]  19 - Start cluster
  uint32_t     filesize;      // [4]  21 - File size
  uint8_t      drive;         // [1]  25 - Logical drive
  uint8_t      internal[38];	// [38] 26 - Internal information, must not be modified
} DOS2_FILE_INFO_BLOCK;

/* ------------------------------------------------------------------ */
/* Standard descriptors                                               */
/* ------------------------------------------------------------------ */
#define  STDIN   0
#define  STDOUT  1
#define  STDERR  2
#define  AUX     3
#define  PRN     4

/* ------------------------------------------------------------------ */
/* File open flags                                                    */
/* ------------------------------------------------------------------ */
#define  O_RDONLY   0x01
#define  O_WRONLY   0x02
#define  O_RDWR     0x00
#define  O_INHERIT  0x04

/* ------------------------------------------------------------------ */
/* File attributes                                                    */
/* ------------------------------------------------------------------ */
#define ATTR_NONE       0x00
#define ATTR_READONLY   0x01
#define ATTR_HIDDEN     0x02
#define ATTR_SYSTEM     0x04
#define ATTR_VOLUME     0x08
#define ATTR_DIRECTORY  0x10
#define ATTR_ARCHIVE    0x20
#define ATTR_RESERVED   0x40
#define ATTR_DEVICE     0x80

/* ------------------------------------------------------------------ */
/* Seek whence                                                        */
/* ------------------------------------------------------------------ */
#define  SEEK_SET  0
#define  SEEK_CUR  1
#define  SEEK_END  2

/* ------------------------------------------------------------------ */
/* MSX-DOS 2.x error codes                                            */
/* ------------------------------------------------------------------ */
#define _OK    0x00    /* No error */

#define _INTER 0xDF    /* Internal error */
#define _NORAM 0xDE    /* Not Enough Memory */
#define _IBDOS 0xDC    /* Invalid MSX-DOS Call */  
#define _IDRV  0xDB    /* Invalid drive */
#define _IFNM  0xDA    /* Invalid filename */ 
#define _IPATH 0xD9    /* Invalid pathname  */
#define _PLONG 0xD8    /* Pathname too long */
#define _NOFIL 0xD7    /* File not found */
#define _NODIR 0xD6    /* Directory not found  */
#define _DRFUL 0xD5    /* Root directory full */
#define _DKFUL 0xD4    /* Disk full */
#define _DUPF  0xD3    /* Duplicate filename  */
#define _DIRE  0xD2    /* Invalid directory move */
#define _FILRO 0xD1    /* Read only file */
#define _DINE  0xD0    /* Directory not empty */
#define _IATTR 0xCF    /* Invalid attributes */
#define _DOT   0xCE    /* Invalid . or .. operation */
#define _SYSX  0xCD    /* System file exists */
#define _DIRX  0xCC    /* Directory exists */
#define _FILEX 0xCB    /* File exists */
#define _FOPEN 0xCA    /* File already in use  */
#define _OV64K 0xC9    /* Cannot transfer above 64K */
#define _FILE  0xC8    /* File allocation error */
#define _EOF   0xC7    /* End of file  */
#define _ACCV  0xC6    /* File access violation  */
#define _IPROC 0xC5    /* Invalid process id  */
#define _NHAND 0xC4    /* No spare file handles */
#define _IHAND 0xC3    /* Invalid file handle */
#define _NOPEN 0xC2    /* File handle not open */
#define _IDEV  0xC1    /* Invalid device operation */
#define _IENV  0xC0    /* Invalid environment string */
#define _ELONG 0xBF    /* Environment string too long */
#define _IDATE 0xBE    /* Invalid date */
#define _ITIME 0xBD    /* Invalid time */
#define _RAMDX 0xBC    /* RAM disk (drive H:) already exists */
#define _NRAMD 0xBB    /* RAM disk does not exist */
#define _HDEAD 0xBA    /* File handle has been deleted */
#define _ISBFN 0xB8    /* Invalid sub-function number */

/* ------------------------------------------------------------------ */
/* Public variables                                                   */
/* ------------------------------------------------------------------ */
extern DOS2_FILE_INFO_BLOCK g_file_info_block;

/* ------------------------------------------------------------------ */
/* Public functions                                                   */
/* ------------------------------------------------------------------ */
uint8_t dos2_direct_console_io(void) __sdcccall(1);

uint16_t dos2_get_login_vector(void) __sdcccall(1);
uint8_t dos2_get_current_drive(void) __sdcccall(1);
void dos2_set_current_drive(const uint8_t drive) __sdcccall(1);

uint8_t dos2_find_first(const uint8_t attrib, const char *path) __sdcccall(1);
uint8_t dos2_find_next(void) __sdcccall(1);

uint8_t dos2_open(const uint8_t mode, const char *path) __sdcccall(1);
uint8_t dos2_close(void) __sdcccall(1);
uint8_t dos2_read(uint8_t *buf, const uint16_t count, uint16_t *bytes_read_out) __sdcccall(1);
uint8_t dos2_seek(const uint8_t mode, const uint32_t offset) __sdcccall(1);

uint8_t dos2_get_current_directory(const uint8_t drive, char *current_path) __sdcccall(1);
uint8_t dos2_change_current_directory(const char *path) __sdcccall(1);

void dos2_terminate(const uint8_t error_code) __sdcccall(1);
void dos2_define_abort_exit_routine(void (*routine)(void)) __sdcccall(1);

uint8_t dos2_get_env(const char *name, char *buf, const uint16_t buf_size) __sdcccall(1);

#endif /* __DOS2_FUNCTIONS_H */
