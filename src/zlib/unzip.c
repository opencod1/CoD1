/*
 * minizip unzip.c (zlib 1.1.4 contrib/minizip), with unzReOpen and the
 * file-info-position calls added.
 *
 * unzlocal_getShort/getLong do one little-endian fread that cannot fail, and
 * unzGetCurrentFileInfo and unzReadCurrentFile take their arguments in a
 * different order.
 */

#include "../qcommon/qcommon.h"
#include "zlib_types.h"

extern int crc32( int crc, unsigned char *buf, unsigned int len );

/* minizip unzip.h */
typedef void *unzFile;

#define UNZ_OK                  (0)
#define UNZ_END_OF_LIST_OF_FILE (-100)
#define UNZ_ERRNO               (Z_ERRNO)
#define UNZ_EOF                 (0)
#define UNZ_PARAMERROR          (-102)
#define UNZ_BADZIPFILE          (-103)
#define UNZ_INTERNALERROR       (-104)
#define UNZ_CRCERROR            (-105)

/* minizip unzip.c */
#define CASESENSITIVITYDEFAULTVALUE 2
#define UNZ_BUFSIZE (16384)
#define UNZ_MAXFILENAMEINZIP (256)
#define SIZECENTRALDIRITEM (0x2e)
#define SIZEZIPLOCALHEADER (0x1e)
#define BUFREADCOMMENT (0x400)

const char unz_copyright[] =
   " unzip 0.15 Copyright 1998 Gilles Vollant ";

/* Defined below, but called before their definitions. */
int unzGoToFirstFile( unzFile file );
int unzCloseCurrentFile( unzFile file );
int unzGoToNextFile( unzFile file );

/* z_stream (56 bytes, the size inflateInit2_ checks) is zlib_types.h's. */

/* minizip's own types (zlib 1.1.4 contrib/minizip). */
typedef struct tm_unz_s {
  unsigned int tm_sec;
  unsigned int tm_min;
  unsigned int tm_hour;
  unsigned int tm_mday;
  unsigned int tm_mon;
  unsigned int tm_year;
} tm_unz;

typedef struct unz_global_info_s {
  unsigned long number_entry;
  unsigned long size_comment;
} unz_global_info;

typedef struct unz_file_info_s {
  unsigned long version;
  unsigned long version_needed;
  unsigned long flag;
  unsigned long compression_method;
  unsigned long dosDate;
  unsigned long crc;
  unsigned long compressed_size;
  unsigned long uncompressed_size;
  unsigned long size_filename;
  unsigned long size_file_extra;
  unsigned long size_file_comment;
  unsigned long disk_num_start;
  unsigned long internal_fa;
  unsigned long external_fa;
  tm_unz tmu_date;
} unz_file_info;

typedef struct unz_file_info_internal_s {
  unsigned long offset_curfile;
} unz_file_info_internal;

typedef struct {
  char *read_buffer;
  z_stream stream;
  unsigned long pos_in_zipfile;
  unsigned long stream_initialised;
  unsigned long offset_local_extrafield;
  unsigned int size_local_extrafield;
  unsigned long pos_local_extrafield;
  unsigned long crc32;
  unsigned long crc32_wait;
  unsigned long rest_read_compressed;
  unsigned long rest_read_uncompressed;
  FILE *file;
  unsigned long compression_method;
  unsigned long byte_before_the_zipfile;
} file_in_zip_read_info_s;

typedef struct {
  FILE *file;
  unz_global_info gi;
  unsigned long byte_before_the_zipfile;
  unsigned long num_file;
  unsigned long pos_in_central_dir;
  unsigned long current_file_ok;
  unsigned long central_pos;
  unsigned long size_central_dir;
  unsigned long offset_central_dir;
  unz_file_info cur_file_info;
  unz_file_info_internal cur_file_info_internal;
  file_in_zip_read_info_s *pfile_in_zip_read;
} unz_s;
/*
 * unzlocal_getShort/getLong do one little-endian fread each and cannot fail.
 * getShort sign-extends.  Little-endian host assumed.
 */
int unzlocal_getShort(FILE *fin, unsigned long *pX)
{
  short v;

  fread(&v, sizeof(v), 1, fin);

  *pX = LittleShort(v);
  return 0;
}

int unzlocal_getLong(FILE *fin, unsigned long *pX)
{
  int v;

  fread(&v, sizeof(v), 1, fin);

  *pX = LittleLong(v);
  return 0;
}

int strcmpcasenosensitive_internal(const char *fileName1, const char *fileName2)
{
  for ( ;; )
  {
    char c1 = *(fileName1++);
    char c2 = *(fileName2++);
    if ( c1 >= 'a' && c1 <= 'z' )
      c1 -= 0x20;
    if ( c2 >= 'a' && c2 <= 'z' )
      c2 -= 0x20;
    if ( c1 == '\0' )
      return ( c2 == '\0' ) ? 0 : -1;
    if ( c2 == '\0' )
      return 1;
    if ( c1 < c2 )
      return -1;
    if ( c1 > c2 )
      return 1;
  }
}

int unzStringFileNameCompare(const char *fileName1, const char *fileName2, int iCaseSensitivity)
{
  if ( iCaseSensitivity == 0 )
    iCaseSensitivity = CASESENSITIVITYDEFAULTVALUE;
  if ( iCaseSensitivity == 1 )
    return strcmp(fileName1, fileName2);
  return strcmpcasenosensitive_internal(fileName1, fileName2);
}

unsigned long unzlocal_SearchCentralDir(FILE *fin)
{
  unsigned char *buf;
  unsigned long uSizeFile;
  unsigned long uBackRead;
  unsigned long uMaxBack = 0xffff; /* maximum size of global comment */
  unsigned long uPosFound = 0;

  if ( fseek(fin, 0, SEEK_END) != 0 )
    return 0;

  uSizeFile = ftell(fin);

  if ( uMaxBack > uSizeFile )
    uMaxBack = uSizeFile;

  buf = (unsigned char *)malloc(BUFREADCOMMENT + 4);
  if ( buf == NULL )
    return 0;

  uBackRead = 4;
  while ( uBackRead < uMaxBack )
  {
    unsigned long uReadSize, uReadPos;
    int i;
    if ( uBackRead + BUFREADCOMMENT > uMaxBack )
      uBackRead = uMaxBack;
    else
      uBackRead += BUFREADCOMMENT;
    uReadPos = uSizeFile - uBackRead;

    uReadSize = ((BUFREADCOMMENT + 4) < (uSizeFile - uReadPos)) ?
                (BUFREADCOMMENT + 4) : (uSizeFile - uReadPos);
    if ( fseek(fin, uReadPos, SEEK_SET) != 0 )
      break;

    if ( fread(buf, (unsigned int)uReadSize, 1, fin) != 1 )
      break;

    for ( i = (int)uReadSize - 3; (i--) > 0; )
      if ( ((*(buf + i)) == 0x50) && ((*(buf + i + 1)) == 0x4b) &&
           ((*(buf + i + 2)) == 0x05) && ((*(buf + i + 3)) == 0x06) )
      {
        uPosFound = uReadPos + i;
        break;
      }

    if ( uPosFound != 0 )
      break;
  }
  if ( buf )
    free(buf);
  return uPosFound;
}

/*
 * Open a second handle on a pak, with its own FILE* but sharing the parsed
 * central directory, so several files inside one pak can be open at once.
 */
unzFile unzReOpen(const char *path, unzFile file)
{
  unz_s *s;
  FILE *fin;

  fin = fopen(path, "rb");
  if ( fin == NULL )
    return NULL;

  s = (unz_s *)malloc(sizeof(unz_s));
  Com_Memcpy(s, (unz_s *)file, sizeof(unz_s));

  s->file = fin;
  s->pfile_in_zip_read = NULL;

  return (unzFile)s;
}

unzFile unzOpen(const char *path)
{
  unz_s us;
  unz_s *s;
  unsigned long central_pos, uL;
  FILE *fin;

  unsigned long number_disk;
  unsigned long number_disk_with_CD;
  unsigned long number_entry_CD;

  int err = 0;

  fin = fopen(path, "rb");
  if ( fin == NULL )
    return NULL;

  central_pos = unzlocal_SearchCentralDir(fin);
  if ( central_pos == 0 )
    err = UNZ_ERRNO;

  if ( fseek(fin, central_pos, SEEK_SET) != 0 )
    err = UNZ_ERRNO;

  /* the signature, already checked */
  if ( unzlocal_getLong(fin, &uL) != UNZ_OK )
    err = UNZ_ERRNO;

  /* number of this disk */
  if ( unzlocal_getShort(fin, &number_disk) != UNZ_OK )
    err = UNZ_ERRNO;

  /* number of the disk with the start of the central directory */
  if ( unzlocal_getShort(fin, &number_disk_with_CD) != UNZ_OK )
    err = UNZ_ERRNO;

  /* total number of entries in the central dir on this disk */
  if ( unzlocal_getShort(fin, &us.gi.number_entry) != UNZ_OK )
    err = UNZ_ERRNO;

  /* total number of entries in the central dir */
  if ( unzlocal_getShort(fin, &number_entry_CD) != UNZ_OK )
    err = UNZ_ERRNO;

  if ( (number_entry_CD != us.gi.number_entry) ||
       (number_disk_with_CD != 0) ||
       (number_disk != 0) )
    err = UNZ_BADZIPFILE;

  /* size of the central directory */
  if ( unzlocal_getLong(fin, &us.size_central_dir) != UNZ_OK )
    err = UNZ_ERRNO;

  /* offset of start of central directory with respect to the starting disk number */
  if ( unzlocal_getLong(fin, &us.offset_central_dir) != UNZ_OK )
    err = UNZ_ERRNO;

  /* zipfile comment length */
  if ( unzlocal_getShort(fin, &us.gi.size_comment) != UNZ_OK )
    err = UNZ_ERRNO;

  if ( (central_pos < us.offset_central_dir + us.size_central_dir) &&
       (err == UNZ_OK) )
    err = UNZ_BADZIPFILE;

  if ( err != UNZ_OK )
  {
    fclose(fin);
    return NULL;
  }

  us.file = fin;
  us.byte_before_the_zipfile = central_pos -
                               (us.offset_central_dir + us.size_central_dir);
  us.central_pos = central_pos;
  us.pfile_in_zip_read = NULL;

  s = (unz_s *)malloc(sizeof(unz_s));
  *s = us;
  unzGoToFirstFile((unzFile)s);
  return (unzFile)s;
}

int unzClose(unzFile file)
{
  unz_s *s;
  if ( file == NULL )
    return UNZ_PARAMERROR;
  s = (unz_s *)file;

  if ( s->pfile_in_zip_read != NULL )
    unzCloseCurrentFile(file);

  fclose(s->file);
  free(s);
  return UNZ_OK;
}

int unzGetGlobalInfo(unzFile file, unz_global_info *pglobal_info)
{
  unz_s *s;

  if ( file == NULL )
    return UNZ_PARAMERROR;
  s = (unz_s *)file;
  *pglobal_info = s->gi;
  return 0;
}

void unzlocal_DosDateToTmuDate(uLong ulDosDate, tm_unz *ptm)
{
  uLong uDate;

  uDate = (uLong)(ulDosDate >> 16);
  ptm->tm_mday = (uInt)(uDate & 0x1f);
  ptm->tm_mon = (uInt)((((uDate) & 0x1E0) / 0x20) - 1);
  ptm->tm_year = (uInt)(((uDate & 0x0FE00) / 0x0200) + 1980);

  ptm->tm_hour = (uInt)((ulDosDate & 0xF800) / 0x800);
  ptm->tm_min = (uInt)((ulDosDate & 0x7E0) / 0x20);
  ptm->tm_sec = (uInt)(2 * (ulDosDate & 0x1f));
}

int unzlocal_GetCurrentFileInfoInternal(
        unzFile file,
        unz_file_info *pfile_info,
        unz_file_info_internal *pfile_info_internal,
        char *szFileName,
        uLong fileNameBufferSize,
        void *extraField,
        uLong extraFieldBufferSize,
        char *szComment,
        uLong commentBufferSize)
{
  unz_s *s;
  unz_file_info file_info;
  unz_file_info_internal file_info_internal;
  int err = 0;
  unsigned long uMagic;
  long lSeek = 0;

  if ( file == NULL )
    return UNZ_PARAMERROR;
  s = (unz_s *)file;
  if ( fseek(s->file, s->pos_in_central_dir + s->byte_before_the_zipfile, SEEK_SET) != 0 )
    err = UNZ_ERRNO;

  /* we check the magic */
  if ( err == UNZ_OK )
  {
    if ( unzlocal_getLong(s->file, &uMagic) != UNZ_OK )
      err = UNZ_ERRNO;
    else if ( uMagic != 0x02014b50 )
      err = UNZ_BADZIPFILE;
  }

  if ( unzlocal_getShort(s->file, &file_info.version) != UNZ_OK )
    err = UNZ_ERRNO;

  if ( unzlocal_getShort(s->file, &file_info.version_needed) != UNZ_OK )
    err = UNZ_ERRNO;

  if ( unzlocal_getShort(s->file, &file_info.flag) != UNZ_OK )
    err = UNZ_ERRNO;

  if ( unzlocal_getShort(s->file, &file_info.compression_method) != UNZ_OK )
    err = UNZ_ERRNO;

  if ( unzlocal_getLong(s->file, &file_info.dosDate) != UNZ_OK )
    err = UNZ_ERRNO;

  unzlocal_DosDateToTmuDate(file_info.dosDate, &file_info.tmu_date);

  if ( unzlocal_getLong(s->file, &file_info.crc) != UNZ_OK )
    err = UNZ_ERRNO;

  if ( unzlocal_getLong(s->file, &file_info.compressed_size) != UNZ_OK )
    err = UNZ_ERRNO;

  if ( unzlocal_getLong(s->file, &file_info.uncompressed_size) != UNZ_OK )
    err = UNZ_ERRNO;

  if ( unzlocal_getShort(s->file, &file_info.size_filename) != UNZ_OK )
    err = UNZ_ERRNO;

  if ( unzlocal_getShort(s->file, &file_info.size_file_extra) != UNZ_OK )
    err = UNZ_ERRNO;

  if ( unzlocal_getShort(s->file, &file_info.size_file_comment) != UNZ_OK )
    err = UNZ_ERRNO;

  if ( unzlocal_getShort(s->file, &file_info.disk_num_start) != UNZ_OK )
    err = UNZ_ERRNO;

  if ( unzlocal_getShort(s->file, &file_info.internal_fa) != UNZ_OK )
    err = UNZ_ERRNO;

  if ( unzlocal_getLong(s->file, &file_info.external_fa) != UNZ_OK )
    err = UNZ_ERRNO;

  if ( unzlocal_getLong(s->file, &file_info_internal.offset_curfile) != UNZ_OK )
    err = UNZ_ERRNO;

  lSeek += file_info.size_filename;
  if ( (err == UNZ_OK) && (szFileName != NULL) )
  {
    unsigned long uSizeRead;
    if ( file_info.size_filename < fileNameBufferSize )
    {
      *(szFileName + file_info.size_filename) = '\0';
      uSizeRead = file_info.size_filename;
    }
    else
      uSizeRead = fileNameBufferSize;

    if ( (file_info.size_filename > 0) && (fileNameBufferSize > 0) )
      if ( fread(szFileName, (unsigned int)uSizeRead, 1, s->file) != 1 )
        err = UNZ_ERRNO;
    lSeek -= uSizeRead;
  }

  if ( (err == UNZ_OK) && (extraField != NULL) )
  {
    unsigned long uSizeRead;
    if ( file_info.size_file_extra < extraFieldBufferSize )
      uSizeRead = file_info.size_file_extra;
    else
      uSizeRead = extraFieldBufferSize;

    if ( lSeek != 0 )
    {
      if ( fseek(s->file, lSeek, SEEK_CUR) == 0 )
        lSeek = 0;
      else
        err = UNZ_ERRNO;
    }
    if ( (file_info.size_file_extra > 0) && (extraFieldBufferSize > 0) )
      if ( fread(extraField, (unsigned int)uSizeRead, 1, s->file) != 1 )
        err = UNZ_ERRNO;
    lSeek += file_info.size_file_extra - uSizeRead;
  }
  else
    lSeek += file_info.size_file_extra;

  if ( (err == UNZ_OK) && (szComment != NULL) )
  {
    unsigned long uSizeRead;
    if ( file_info.size_file_comment < commentBufferSize )
    {
      *(szComment + file_info.size_file_comment) = '\0';
      uSizeRead = file_info.size_file_comment;
    }
    else
      uSizeRead = commentBufferSize;

    if ( lSeek != 0 )
    {
      if ( fseek(s->file, lSeek, SEEK_CUR) == 0 )
        lSeek = 0;
      else
        err = UNZ_ERRNO;
    }
    if ( (file_info.size_file_comment > 0) && (commentBufferSize > 0) )
      if ( fread(szComment, (unsigned int)uSizeRead, 1, s->file) != 1 )
        err = UNZ_ERRNO;
    lSeek += file_info.size_file_comment - uSizeRead;
  }
  else
    lSeek += file_info.size_file_comment;

  if ( (err == UNZ_OK) && (pfile_info != NULL) )
    *pfile_info = file_info;

  if ( (err == UNZ_OK) && (pfile_info_internal != NULL) )
    *pfile_info_internal = file_info_internal;

  return err;
}

/* Not minizip's argument order. */
int unzGetCurrentFileInfo(
        char *szComment,
        uLong extraFieldBufferSize,
        uLong commentBufferSize,
        unzFile file,
        unz_file_info *pfile_info,
        char *szFileName,
        uLong fileNameBufferSize,
        void *extraField)
{
  return unzlocal_GetCurrentFileInfoInternal(file, pfile_info, NULL,
                                             szFileName, fileNameBufferSize,
                                             extraField, extraFieldBufferSize,
                                             szComment, commentBufferSize);
}

int unzGoToFirstFile(unzFile file)
{
  int err = UNZ_OK;
  unz_s *s;
  if ( file == NULL )
    return UNZ_PARAMERROR;
  s = (unz_s *)file;
  s->pos_in_central_dir = s->offset_central_dir;
  s->num_file = 0;
  err = unzlocal_GetCurrentFileInfoInternal(file, &s->cur_file_info,
                                            &s->cur_file_info_internal,
                                            NULL, 0, NULL, 0, NULL, 0);
  s->current_file_ok = (err == UNZ_OK);
  return err;
}

int unzGoToNextFile(unzFile file)
{
  unz_s *s;
  int err;

  if ( file == NULL )
    return UNZ_PARAMERROR;
  s = (unz_s *)file;
  if ( !s->current_file_ok )
    return UNZ_END_OF_LIST_OF_FILE;
  if ( s->num_file + 1 == s->gi.number_entry )
    return UNZ_END_OF_LIST_OF_FILE;

  s->pos_in_central_dir += SIZECENTRALDIRITEM + s->cur_file_info.size_filename +
                           s->cur_file_info.size_file_extra + s->cur_file_info.size_file_comment;
  s->num_file++;
  err = unzlocal_GetCurrentFileInfoInternal(file, &s->cur_file_info,
                                            &s->cur_file_info_internal,
                                            NULL, 0, NULL, 0, NULL, 0);
  s->current_file_ok = (err == UNZ_OK);
  return err;
}

/* With unzSetCurrentFileInfoPosition below, lets the filesystem cache one
 * position per entry and seek straight back to it later instead of re-walking
 * the central directory. */
int unzGetCurrentFileInfoPosition(unzFile file, unsigned long *pos)
{
  unz_s *s;

  if ( file == NULL )
    return UNZ_PARAMERROR;
  s = (unz_s *)file;

  *pos = s->pos_in_central_dir;
  return UNZ_OK;
}

/* The other half of the id pair.  Always returns UNZ_OK; success is recorded
 * in current_file_ok, which unzOpenCurrentFile checks. */
int unzSetCurrentFileInfoPosition(unzFile file, unsigned long pos)
{
  unz_s *s;
  int err;

  if ( file == NULL )
    return UNZ_PARAMERROR;
  s = (unz_s *)file;

  s->pos_in_central_dir = pos;
  err = unzlocal_GetCurrentFileInfoInternal(file, &s->cur_file_info,
                                            &s->cur_file_info_internal,
                                            NULL, 0, NULL, 0, NULL, 0);
  s->current_file_ok = (err == UNZ_OK);
  return UNZ_OK;
}

int unzLocateFile(unzFile file, const char *szFileName, int iCaseSensitivity)
{
  unz_s *s;
  int err;

  uLong num_fileSaved;
  uLong pos_in_central_dirSaved;

  if ( file == NULL )
    return UNZ_PARAMERROR;

  if ( strlen(szFileName) >= UNZ_MAXFILENAMEINZIP )
    return UNZ_PARAMERROR;

  s = (unz_s *)file;
  if ( !s->current_file_ok )
    return UNZ_END_OF_LIST_OF_FILE;

  num_fileSaved = s->num_file;
  pos_in_central_dirSaved = s->pos_in_central_dir;

  err = unzGoToFirstFile(file);

  while ( err == UNZ_OK )
  {
    char szCurrentFileName[UNZ_MAXFILENAMEINZIP + 1];
    unzGetCurrentFileInfo(NULL, 0, 0, file, NULL,
                          szCurrentFileName, sizeof(szCurrentFileName) - 1, NULL);
    if ( unzStringFileNameCompare(szCurrentFileName, szFileName, iCaseSensitivity) == 0 )
      return UNZ_OK;
    err = unzGoToNextFile(file);
  }

  s->num_file = num_fileSaved;
  s->pos_in_central_dir = pos_in_central_dirSaved;
  return err;
}

/*
 * Check the local file header against the current central directory entry,
 * and return the size of its variable part (filename and extra field).
 *
 * The fields are read into one shared scratch, the getShort/getLong calls
 * written out as plain freads.  Flag bit 3 means the crc and sizes live in
 * the data descriptor, so they are not compared.
 */
int unzlocal_CheckCurrentFileCoherencyHeader(unz_s *s, uInt *piSizeVar,
                                                     uLong *poffset_local_extrafield,
                                                     uInt *psize_local_extrafield)
{
#ifdef SINGLEPLAYER
  uLong uMagic, uData, uFlags;
  uLong size_filename;
  uLong size_extra_field;
  int err = UNZ_OK;
#else
  int uData;            /* read scratch for the inlined getShort/getLong */
  int err = UNZ_OK;
  int uFlags;
  int compression_method;
  int size_filename;
  int size_extra_field;
#endif

  *piSizeVar = 0;
  *poffset_local_extrafield = 0;
  *psize_local_extrafield = 0;

  if ( fseek(s->file, s->cur_file_info_internal.offset_curfile +
                      s->byte_before_the_zipfile, SEEK_SET) )
    return UNZ_ERRNO;
#ifndef SINGLEPLAYER
#if _MSC_VER > 1300
  uData = (int)piSizeVar;   /* the value a short read leaves in uData */
#endif
  fread(&uData, 4u, 1u, s->file);
  if ( uData != 0x04034b50 )
    err = UNZ_BADZIPFILE;
  fread(&uData, 2u, 1u, s->file);       /* version needed, not checked */
  fread(&uData, 2u, 1u, s->file);
  uFlags = (short)uData;
  fread(&uData, 2u, 1u, s->file);
#endif
  if ( err == UNZ_OK )
  {
#ifdef SINGLEPLAYER
    if ( unzlocal_getLong(s->file, &uMagic) != UNZ_OK )
      err = UNZ_ERRNO;
    else if ( uMagic != 0x04034b50 )
#else
    compression_method = s->cur_file_info.compression_method;
    if ( (short)uData != compression_method ||
         compression_method && compression_method != Z_DEFLATED )
#endif
      err = UNZ_BADZIPFILE;
  }
#ifdef SINGLEPLAYER

  if ( unzlocal_getShort(s->file, &uData) != UNZ_OK )
    err = UNZ_ERRNO;

  if ( unzlocal_getShort(s->file, &uFlags) != UNZ_OK )
    err = UNZ_ERRNO;

  if ( unzlocal_getShort(s->file, &uData) != UNZ_OK )
    err = UNZ_ERRNO;
  else if ( err == UNZ_OK && uData != s->cur_file_info.compression_method )
    err = UNZ_BADZIPFILE;

  if ( err == UNZ_OK && s->cur_file_info.compression_method != 0 &&
       s->cur_file_info.compression_method != Z_DEFLATED )
    err = UNZ_BADZIPFILE;

  if ( unzlocal_getLong(s->file, &uData) != UNZ_OK )   /* date/time */
    err = UNZ_ERRNO;

  if ( unzlocal_getLong(s->file, &uData) != UNZ_OK )   /* crc */
    err = UNZ_ERRNO;
  else if ( err == UNZ_OK && uData != s->cur_file_info.crc && (uFlags & 8) == 0 )
    err = UNZ_BADZIPFILE;

  if ( unzlocal_getLong(s->file, &uData) != UNZ_OK )   /* size compr */
    err = UNZ_ERRNO;
  else if ( err == UNZ_OK && uData != s->cur_file_info.compressed_size && (uFlags & 8) == 0 )
    err = UNZ_BADZIPFILE;

  if ( unzlocal_getLong(s->file, &uData) != UNZ_OK )   /* size uncompr */
    err = UNZ_ERRNO;
  else if ( err == UNZ_OK && uData != s->cur_file_info.uncompressed_size && (uFlags & 8) == 0 )
    err = UNZ_BADZIPFILE;

  if ( unzlocal_getShort(s->file, &size_filename) != UNZ_OK )
    err = UNZ_ERRNO;
  else if ( err == UNZ_OK && size_filename != s->cur_file_info.size_filename )
    err = UNZ_BADZIPFILE;

  *piSizeVar += (uInt)size_filename;

  if ( unzlocal_getShort(s->file, &size_extra_field) != UNZ_OK )
    err = UNZ_ERRNO;
  *poffset_local_extrafield = s->cur_file_info_internal.offset_curfile +
                              SIZEZIPLOCALHEADER + size_filename;
  *psize_local_extrafield = (uInt)size_extra_field;

  *piSizeVar += (uInt)size_extra_field;

#else
  fread(&uData, 4u, 1u, s->file);       /* date/time */
  fread(&uData, 4u, 1u, s->file);       /* crc */
  if ( err == UNZ_OK && uData != s->cur_file_info.crc && (uFlags & 8) == 0 )
    err = UNZ_BADZIPFILE;
  fread(&uData, 4u, 1u, s->file);       /* size compr */
  if ( err == UNZ_OK && uData != s->cur_file_info.compressed_size && (uFlags & 8) == 0 )
    err = UNZ_BADZIPFILE;
  fread(&uData, 4u, 1u, s->file);       /* size uncompr */
  if ( err == UNZ_OK && uData != s->cur_file_info.uncompressed_size && (uFlags & 8) == 0 )
    err = UNZ_BADZIPFILE;
  fread(&uData, 2u, 1u, s->file);
  size_filename = (short)uData;
  if ( err == UNZ_OK && (short)uData != s->cur_file_info.size_filename )
    err = UNZ_BADZIPFILE;
  *piSizeVar += (short)uData;
  fread(&uData, 2u, 1u, s->file);
  size_extra_field = (short)uData;
  *poffset_local_extrafield = s->cur_file_info_internal.offset_curfile +
                              size_filename + SIZEZIPLOCALHEADER;
  *psize_local_extrafield = size_extra_field;
  *piSizeVar += size_extra_field;
#endif
  return err;
}

int unzOpenCurrentFile(unzFile file)
{
  int err = 0;
  int Store;
  unsigned int iSizeVar;
  unz_s *s;
  file_in_zip_read_info_s *pfile_in_zip_read_info;
  unsigned long offset_local_extrafield;
  unsigned int size_local_extrafield;

  if ( file == NULL )
    return UNZ_PARAMERROR;
  s = (unz_s *)file;
  if ( !s->current_file_ok )
    return UNZ_PARAMERROR;

  if ( s->pfile_in_zip_read != NULL )
    unzCloseCurrentFile(file);

  if ( unzlocal_CheckCurrentFileCoherencyHeader(s, &iSizeVar,
         &offset_local_extrafield, &size_local_extrafield) != UNZ_OK )
    return UNZ_BADZIPFILE;

  pfile_in_zip_read_info = (file_in_zip_read_info_s *)malloc(sizeof(file_in_zip_read_info_s));
  if ( pfile_in_zip_read_info == NULL )
    return UNZ_INTERNALERROR;

  pfile_in_zip_read_info->read_buffer = (char *)malloc(UNZ_BUFSIZE);
  pfile_in_zip_read_info->offset_local_extrafield = offset_local_extrafield;
  pfile_in_zip_read_info->size_local_extrafield = size_local_extrafield;
  pfile_in_zip_read_info->pos_local_extrafield = 0;

  if ( pfile_in_zip_read_info->read_buffer == NULL )
  {
    if ( pfile_in_zip_read_info )
      free(pfile_in_zip_read_info);
    return UNZ_INTERNALERROR;
  }

  pfile_in_zip_read_info->stream_initialised = 0;

  if ( (s->cur_file_info.compression_method != 0) &&
       (s->cur_file_info.compression_method != Z_DEFLATED) )
    err = UNZ_BADZIPFILE;
  Store = s->cur_file_info.compression_method == 0;

  pfile_in_zip_read_info->crc32_wait = s->cur_file_info.crc;
  pfile_in_zip_read_info->crc32 = 0;
  pfile_in_zip_read_info->compression_method = s->cur_file_info.compression_method;
  pfile_in_zip_read_info->file = s->file;
  pfile_in_zip_read_info->byte_before_the_zipfile = s->byte_before_the_zipfile;

  pfile_in_zip_read_info->stream.total_out = 0;

  if ( !Store )
  {
    pfile_in_zip_read_info->stream.zalloc = 0;
    pfile_in_zip_read_info->stream.zfree = 0;
    pfile_in_zip_read_info->stream.opaque = 0;

    err = inflateInit2_(&pfile_in_zip_read_info->stream, -MAX_WBITS, ZLIB_VERSION, sizeof(z_stream));
    if ( err == Z_OK )
      pfile_in_zip_read_info->stream_initialised = 1;
  }
  pfile_in_zip_read_info->rest_read_compressed = s->cur_file_info.compressed_size;
  pfile_in_zip_read_info->rest_read_uncompressed = s->cur_file_info.uncompressed_size;

  pfile_in_zip_read_info->pos_in_zipfile =
      s->cur_file_info_internal.offset_curfile + 30 + iSizeVar;

  pfile_in_zip_read_info->stream.avail_in = 0;

  s->pfile_in_zip_read = pfile_in_zip_read_info;
  return 0;
}

/* The arguments are (file, len, buf), not minizip's (file, buf, len). */
int unzReadCurrentFile(unzFile file, unsigned len, void *buf)
{
  int err = 0;
  unsigned int iRead = 0;
  unz_s *s;
  file_in_zip_read_info_s *pfile_in_zip_read_info;
  if ( file == NULL )
    return UNZ_PARAMERROR;
  s = (unz_s *)file;
  pfile_in_zip_read_info = s->pfile_in_zip_read;

  if ( pfile_in_zip_read_info == NULL )
    return UNZ_PARAMERROR;

  if ( (pfile_in_zip_read_info->read_buffer == NULL) )
    return UNZ_END_OF_LIST_OF_FILE;
  if ( len == 0 )
    return 0;

  pfile_in_zip_read_info->stream.next_out = (unsigned char *)buf;

  pfile_in_zip_read_info->stream.avail_out = (unsigned int)len;

  if ( len > pfile_in_zip_read_info->rest_read_uncompressed )
    pfile_in_zip_read_info->stream.avail_out =
      (unsigned int)pfile_in_zip_read_info->rest_read_uncompressed;

  while ( pfile_in_zip_read_info->stream.avail_out > 0 )
  {
    if ( (pfile_in_zip_read_info->stream.avail_in == 0) &&
         (pfile_in_zip_read_info->rest_read_compressed > 0) )
    {
      uInt uReadThis = UNZ_BUFSIZE;
      if ( pfile_in_zip_read_info->rest_read_compressed < uReadThis )
        uReadThis = (unsigned int)pfile_in_zip_read_info->rest_read_compressed;
      if ( uReadThis == 0 )
        return UNZ_EOF;
      if ( fseek(pfile_in_zip_read_info->file,
                 pfile_in_zip_read_info->pos_in_zipfile +
                 pfile_in_zip_read_info->byte_before_the_zipfile, SEEK_SET) != 0 )
        return UNZ_ERRNO;
      if ( fread(pfile_in_zip_read_info->read_buffer, uReadThis, 1,
                 pfile_in_zip_read_info->file) != 1 )
        return UNZ_ERRNO;
      pfile_in_zip_read_info->pos_in_zipfile += uReadThis;

      pfile_in_zip_read_info->rest_read_compressed -= uReadThis;

      pfile_in_zip_read_info->stream.next_in =
        (unsigned char *)pfile_in_zip_read_info->read_buffer;
      pfile_in_zip_read_info->stream.avail_in = (unsigned int)uReadThis;
    }

    if ( pfile_in_zip_read_info->compression_method == 0 )
    {
      unsigned int uDoCopy, i;
      if ( pfile_in_zip_read_info->stream.avail_out <
           pfile_in_zip_read_info->stream.avail_in )
        uDoCopy = pfile_in_zip_read_info->stream.avail_out;
      else
        uDoCopy = pfile_in_zip_read_info->stream.avail_in;

      for ( i = 0; i < uDoCopy; i++ )
        *(pfile_in_zip_read_info->stream.next_out + i) =
          *(pfile_in_zip_read_info->stream.next_in + i);

      pfile_in_zip_read_info->crc32 = crc32(pfile_in_zip_read_info->crc32,
                                            pfile_in_zip_read_info->stream.next_out,
                                            uDoCopy);
      pfile_in_zip_read_info->rest_read_uncompressed -= uDoCopy;
      pfile_in_zip_read_info->stream.avail_in -= uDoCopy;
      pfile_in_zip_read_info->stream.avail_out -= uDoCopy;
      pfile_in_zip_read_info->stream.next_out += uDoCopy;
      pfile_in_zip_read_info->stream.next_in += uDoCopy;
      pfile_in_zip_read_info->stream.total_out += uDoCopy;
      iRead += uDoCopy;
    }
    else
    {
      unsigned long uTotalOutBefore, uTotalOutAfter;
      const unsigned char *bufBefore;
      unsigned long uOutThis;
      int flush = Z_SYNC_FLUSH;

      uTotalOutBefore = pfile_in_zip_read_info->stream.total_out;
      bufBefore = pfile_in_zip_read_info->stream.next_out;

      err = inflate(&pfile_in_zip_read_info->stream, flush);

      uTotalOutAfter = pfile_in_zip_read_info->stream.total_out;
      uOutThis = uTotalOutAfter - uTotalOutBefore;

      pfile_in_zip_read_info->crc32 =
        crc32(pfile_in_zip_read_info->crc32, (unsigned char *)bufBefore,
              (unsigned int)(uOutThis));

      pfile_in_zip_read_info->rest_read_uncompressed -= uOutThis;

      iRead += (unsigned int)(uTotalOutAfter - uTotalOutBefore);

      if ( err == Z_STREAM_END )
        return (iRead == 0) ? UNZ_EOF : iRead;
      if ( err != Z_OK )
        break;
    }
  }

  if ( err == Z_OK )
    return iRead;
  return err;
}

int unztell(unzFile file)
{
  unz_s *s;
  file_in_zip_read_info_s *pfile_in_zip_read_info;
  if ( file == NULL )
    return UNZ_PARAMERROR;
  s = (unz_s *)file;
  pfile_in_zip_read_info = s->pfile_in_zip_read;

  if ( pfile_in_zip_read_info == NULL )
    return UNZ_PARAMERROR;

  return (int)pfile_in_zip_read_info->stream.total_out;
}

int unzeof(unzFile file)
{
  unz_s *s;
  file_in_zip_read_info_s *pfile_in_zip_read_info;
  if ( file == NULL )
    return UNZ_PARAMERROR;
  s = (unz_s *)file;
  pfile_in_zip_read_info = s->pfile_in_zip_read;

  if ( pfile_in_zip_read_info == NULL )
    return UNZ_PARAMERROR;

  if ( pfile_in_zip_read_info->rest_read_uncompressed == 0 )
    return 1;
  else
    return 0;
}

/*
 * Beware: as in zlib 1.1.4's minizip, the fread reads size_to_read (the
 * unclamped remainder) rather than read_now, so a buffer smaller than the
 * local extra field is overrun.  Nothing calls this.
 */
int unzGetLocalExtrafield(unzFile file, void *buf, unsigned len)
{
  unz_s *s;
  file_in_zip_read_info_s *pfile_in_zip_read_info;
  uInt read_now;
  uLong size_to_read;

  if ( file == NULL )
    return UNZ_PARAMERROR;
  s = (unz_s *)file;
  pfile_in_zip_read_info = s->pfile_in_zip_read;

  if ( pfile_in_zip_read_info == NULL )
    return UNZ_PARAMERROR;

  size_to_read = (pfile_in_zip_read_info->size_local_extrafield -
                  pfile_in_zip_read_info->pos_local_extrafield);

  if ( buf == NULL )
    return (int)size_to_read;

  if ( len > size_to_read )
    read_now = (uInt)size_to_read;
  else
    read_now = (uInt)len;

  if ( read_now == 0 )
    return 0;

  if ( fseek(pfile_in_zip_read_info->file,
             pfile_in_zip_read_info->offset_local_extrafield +
             pfile_in_zip_read_info->pos_local_extrafield, SEEK_SET) != 0 )
    return UNZ_ERRNO;

  if ( fread(buf, (uInt)size_to_read, 1, pfile_in_zip_read_info->file) != 1 )
    return UNZ_ERRNO;

  return (int)read_now;
}

int unzCloseCurrentFile(unzFile file)
{
  int err = UNZ_OK;

  unz_s *s;
  file_in_zip_read_info_s *pfile_in_zip_read_info;
  if ( file == NULL )
    return UNZ_PARAMERROR;
  s = (unz_s *)file;
  pfile_in_zip_read_info = s->pfile_in_zip_read;

  if ( pfile_in_zip_read_info == NULL )
    return UNZ_PARAMERROR;

  if ( pfile_in_zip_read_info->rest_read_uncompressed == 0 )
  {
    if ( pfile_in_zip_read_info->crc32 != pfile_in_zip_read_info->crc32_wait )
      err = UNZ_CRCERROR;
  }

  free(pfile_in_zip_read_info->read_buffer);
  pfile_in_zip_read_info->read_buffer = NULL;
  if ( pfile_in_zip_read_info->stream_initialised )
    inflateEnd(&pfile_in_zip_read_info->stream);

  pfile_in_zip_read_info->stream_initialised = 0;
  free(pfile_in_zip_read_info);

  s->pfile_in_zip_read = NULL;

  return err;
}

/* Writing *szComment before the NULL test further down is minizip's own
 * shape. */
int unzGetGlobalComment(unzFile file, char *szComment, uLong uSizeBuf)
{
  unz_s *s;
  uLong uReadThis;
  if ( file == NULL )
    return UNZ_PARAMERROR;
  s = (unz_s *)file;

  uReadThis = uSizeBuf;
  if ( uReadThis > s->gi.size_comment )
    uReadThis = s->gi.size_comment;

  if ( fseek(s->file, s->central_pos + 22, SEEK_SET) != 0 )
    return UNZ_ERRNO;

  if ( uReadThis > 0 )
  {
    *szComment = '\0';
    if ( fread(szComment, (uInt)uReadThis, 1, s->file) != 1 )
      return UNZ_ERRNO;
  }

  if ( (szComment != NULL) && (uSizeBuf > s->gi.size_comment) )
    *(szComment + s->gi.size_comment) = '\0';
  return (int)uReadThis;
}
#ifndef SINGLEPLAYER

/*
====================
unz_SwapShort
====================
*/
void unz_SwapShort( void ) {
}

/*
====================
unz_SwapLong
====================
*/
void unz_SwapLong( void ) {
}
#endif
