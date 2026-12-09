/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damages
 * arising from the use of this software.
 */

#include <assert.h>
#include <errno.h>

#include "FileStream.h"

#define _Class _FileStream

#pragma mark - FileStream

/**
 * @see Object::copy(const Object *)
 */
static Object *copy(const Object *self) {

  (void) self;
  return NULL;
}

/**
 * @fn void FileStream::close(Stream *self)
 * @memberof FileStream
 */
static void closeStream(Stream *self) {

  FileStream *this = (FileStream *) self;
  if (this->file) {
    $(this->file, close);
  }
  this->file = release(this->file);
  this->stream.capabilities = 0;
  this->stream.status = StreamStatusClosed;
}

/**
 * @fn bool FileStream::flush(Stream *self)
 * @memberof FileStream
 */
static bool flushStream(Stream *self) {

  if (self->status == StreamStatusClosed) {
    return false;
  }

  self->status = StreamStatusReady;
  return true;
}

/**
 * @fn FileStream *FileStream::initWithFile(FileStream *self, File *file)
 * @memberof FileStream
 */
static FileStream *initWithFile(FileStream *self, File *file) {

  assert(file);
  self = (FileStream *) super(Stream, self, init);
  if (self) {
    self->file = retain(file);
    if ($(file, isReadable)) {
      self->stream.capabilities |= StreamReadable;
    }
    if ($(file, isSeekable)) {
      self->stream.capabilities |= StreamSeekable;
    }
    if ($(file, isWritable)) {
      self->stream.capabilities |= StreamWritable;
    }
  }

  return self;
}

/**
 * @fn FileStream *FileStream::initWithPath(FileStream *self, const char *path,
 * FileMode mode)
 * @memberof FileStream
 */
static FileStream *initWithPath(FileStream *self, const char *path,
                                FileMode mode) {

  File *file = $(alloc(File), initWithPath, path, mode);
  if (!file) {
    return release(self);
  }

  self = $(self, initWithFile, file);
  release(file);
  return self;
}

/**
 * @fn size_t FileStream::read(Stream *self, void *bytes, size_t length)
 * @memberof FileStream
 */
static size_t readStream(Stream *self, void *bytes, size_t length) {

  FileStream *this = (FileStream *) self;
  if (!this->file || !$(this->file, isReadable)) {
    self->status = StreamStatusClosed;
    return 0;
  }
  if (!length) {
    self->status = StreamStatusReady;
    return 0;
  }

  ssize_t count;
  do {
    count = $(this->file, read, bytes, length);
  } while (count < 0 && errno == EINTR);
  if (count > 0) {
    self->status = StreamStatusReady;
    return (size_t) count;
  }
  if (count == 0) {
    self->status = StreamStatusEOF;
    return 0;
  }

  self->status = errno == EAGAIN || errno == EWOULDBLOCK
    ? StreamStatusNotReady
    : StreamStatusError;
  return 0;
}

/**
 * @fn bool FileStream::seek(Stream *self, int64_t offset, int whence)
 * @memberof FileStream
 */
static bool seekStream(Stream *self, int64_t offset, int whence) {

  FileStream *this = (FileStream *) self;
  if (!this->file || !$(this->file, seek, offset, whence)) {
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

  const int64_t offset = $(this->file, tell);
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
  if (!this->file || !$(this->file, isWritable)) {
    self->status = StreamStatusClosed;
    return 0;
  }

  ssize_t count;
  do {
    count = $(this->file, write, bytes, length);
  } while (count < 0 && errno == EINTR);
  if (count >= 0) {
    self->status = count == (ssize_t) length ? StreamStatusReady : StreamStatusNotReady;
    return (size_t) count;
  }

  self->status = errno == EAGAIN || errno == EWOULDBLOCK
    ? StreamStatusNotReady
    : StreamStatusError;
  return 0;
}

#pragma mark - Class lifecycle

/**
 * @see Class::initialize(Class *)
 */
static void initialize(Class *clazz) {

  ObjectInterface *object = (ObjectInterface *) clazz->interface;
  object->copy = copy;

  StreamInterface *stream = (StreamInterface *) clazz->interface;
  stream->close = closeStream;
  stream->flush = flushStream;
  stream->read = readStream;
  stream->seek = seekStream;
  stream->tell = tellStream;
  stream->write = writeStream;

  FileStreamInterface *fileStream = (FileStreamInterface *) clazz->interface;
  fileStream->initWithFile = initWithFile;
  fileStream->initWithPath = initWithPath;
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
