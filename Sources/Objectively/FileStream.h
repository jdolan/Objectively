/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from the use of this software.
 */

#pragma once

#include <stdio.h>

#include <Objectively/Stream.h>

typedef struct FileStream FileStream;
typedef struct FileStreamInterface FileStreamInterface;

struct FileStream {
  Stream stream;
  FileStreamInterface *interface[0];
  FILE *file;
  bool ownsFile;
};

struct FileStreamInterface {
  StreamInterface streamInterface;

  FileStream *(*fileStreamWithPath)(const char *path, const char *mode);
  FileStream *(*initWithFile)(FileStream *self, FILE *file, bool ownsFile, uint32_t capabilities);
  FileStream *(*initWithPath)(FileStream *self, const char *path, const char *mode);
};

OBJECTIVELY_EXPORT Class *_FileStream(void);
