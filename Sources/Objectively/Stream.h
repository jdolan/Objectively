/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from the use of this software.
 */

#pragma once

#include <Objectively/Object.h>

typedef struct Stream Stream;
typedef struct StreamInterface StreamInterface;

typedef enum {
  StreamStatusReady,
  StreamStatusEOF,
  StreamStatusError,
  StreamStatusNotReady,
  StreamStatusClosed,
} StreamStatus;

typedef enum {
  StreamReadable = 1u << 0,
  StreamWritable = 1u << 1,
  StreamSeekable = 1u << 2,
} StreamCapability;

struct Stream {
  Object object;
  StreamInterface *interface[0];
  uint32_t capabilities;
  StreamStatus status;
};

struct StreamInterface {
  ObjectInterface objectInterface;

  uint32_t (*capabilities)(const Stream *self);
  void (*close)(Stream *self);
  bool (*flush)(Stream *self);
  Stream *(*init)(Stream *self);
  size_t (*read)(Stream *self, void *bytes, size_t length);
  StreamStatus (*status)(const Stream *self);
  bool (*seek)(Stream *self, int64_t offset, int whence);
  int64_t (*tell)(const Stream *self);
  size_t (*write)(Stream *self, const void *bytes, size_t length);
};

OBJECTIVELY_EXPORT Class *_Stream(void);
