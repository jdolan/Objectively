/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from the use of this software.
 */

#include <assert.h>
#include <string.h>

#include "FileStream.h"

#define _Class _FileStream

#pragma mark - FileStream

/**
 * @fn uint32_t FileStream::capabilities(const Stream *self)
 * @memberof FileStream
 */
static uint32_t capabilities(const Stream *self) {
  return self->capabilities;
}

/**
 * @fn void FileStream::close(Stream *self)
 * @memberof FileStream
 */
static void closeStream(Stream *self) {

  FileStream *this = (FileStream *) self;
  if (this->file && this->ownsFile) {
    fclose(this->file);
  }

  this->file = NULL;
  this->ownsFile = false;
  this->stream.capabilities = 0;
  this->stream.status = StreamStatusClosed;
}

/**
 * @fn bool FileStream::flush(Stream *self)
 * @memberof FileStream
 */
static bool flushStream(Stream *self) {

  FileStream *this = (FileStream *) self;
  if (!this->file || fflush(this->file) != 0) {
    self->status = StreamStatusError;
    return false;
  }

  self->status = StreamStatusReady;
  return true;
}

/**
 * @fn FileStream *FileStream::fileStreamWithPath(const char *path, const char *mode)
 * @memberof FileStream
 */
static FileStream *fileStreamWithPath(const char *path, const char *mode) {
  return $(alloc(FileStream), initWithPath, path, mode);
}

/**
 * @fn FileStream *FileStream::initWithFile(FileStream *self, FILE *file, bool ownsFile,
 * uint32_t capabilities)
 * @memberof FileStream
 */
static FileStream *initWithFile(FileStream *self, FILE *file, bool ownsFile,
                                uint32_t capabilities) {

  self = (FileStream *) super(Stream, self, init);
  if (self) {
    assert(file);
    self->file = file;
    self->ownsFile = ownsFile;
    self->stream.capabilities = capabilities;
  }

  return self;
}

/**
 * @fn FileStream *FileStream::initWithPath(FileStream *self, const char *path, const char *mode)
 * @memberof FileStream
 */
static FileStream *initWithPath(FileStream *self, const char *path, const char *mode) {

  assert(path);
  assert(mode);

  FILE *file = fopen(path, mode);
  if (!file) {
    return release(self);
  }

  uint32_t capabilities = 0;
  if (strchr(mode, 'r') || strchr(mode, '+')) {
    capabilities |= StreamReadable;
  }
  if (strchr(mode, 'w') || strchr(mode, 'a') || strchr(mode, '+')) {
    capabilities |= StreamWritable;
  }
  if (fseek(file, 0, SEEK_CUR) == 0) {
    capabilities |= StreamSeekable;
  }
  clearerr(file);

  return $(self, initWithFile, file, true, capabilities);
}

/**
 * @fn size_t FileStream::read(Stream *self, void *bytes, size_t length)
 * @memberof FileStream
 */
static size_t readStream(Stream *self, void *bytes, size_t length) {

  FileStream *this = (FileStream *) self;
  if (!length) {
    self->status = StreamStatusReady;
    return 0;
  }

  const size_t count = this->file ? fread(bytes, 1, length, this->file) : 0;
  if (count) {
    self->status = StreamStatusReady;
  } else if (this->file && feof(this->file)) {
    self->status = StreamStatusEOF;
  } else {
    self->status = StreamStatusError;
  }

  return count;
}

/**
 * @fn bool FileStream::seek(Stream *self, int64_t offset, int whence)
 * @memberof FileStream
 */
static bool seek(Stream *self, int64_t offset, int whence) {

  FileStream *this = (FileStream *) self;
  if (!this->file || fseek(this->file, (long) offset, whence) != 0) {
    self->status = StreamStatusError;
    return false;
  }

  self->status = StreamStatusReady;
  return true;
}

/**
 * @fn int64_t FileStream::tell(const Stream *self)
 * @memberof FileStream
 */
static int64_t tellStream(const Stream *self) {

  const FileStream *this = (const FileStream *) self;
  if (!this->file) {
    ((Stream *) self)->status = StreamStatusError;
    return -1;
  }

  const long offset = ftell(this->file);
  if (offset < 0) {
    ((Stream *) self)->status = StreamStatusError;
    return -1;
  }

  return offset;
}

/**
 * @fn size_t FileStream::write(Stream *self, const void *bytes, size_t length)
 * @memberof FileStream
 */
static size_t writeStream(Stream *self, const void *bytes, size_t length) {

  FileStream *this = (FileStream *) self;
  const size_t count = this->file ? fwrite(bytes, 1, length, this->file) : 0;
  if (count == length) {
    self->status = StreamStatusReady;
  } else {
    self->status = StreamStatusError;
  }

  return count;
}

#pragma mark - Class lifecycle

/**
 * @see Class::initialize(Class *)
 */
static void initialize(Class *clazz) {

  StreamInterface *stream = (StreamInterface *) clazz->interface;
  stream->capabilities = capabilities;
  stream->close = closeStream;
  stream->flush = flushStream;
  stream->read = readStream;
  stream->seek = seek;
  stream->tell = tellStream;
  stream->write = writeStream;

  ((FileStreamInterface *) clazz->interface)->fileStreamWithPath = fileStreamWithPath;
  ((FileStreamInterface *) clazz->interface)->initWithFile = initWithFile;
  ((FileStreamInterface *) clazz->interface)->initWithPath = initWithPath;
}

/**
 * @fn Class *FileStream::_FileStream(void)
 * @brief The FileStream archetype.
 * @return The FileStream Class.
 * @memberof FileStream
 */
Class *_FileStream(void) {
  static Class *clazz;
  static Once once;

  do_once(&once, {
    clazz = _initialize(&(const ClassDef) {
      .name = "FileStream",
      .superclass = _Stream(),
      .instanceSize = sizeof(FileStream),
      .interfaceSize = sizeof(FileStreamInterface),
      .initialize = initialize,
    });
  });

  return clazz;
}

#undef _Class
