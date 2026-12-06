/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from the use of this software.
 */

#pragma once

#include <stdint.h>

#include <Objectively/Stream.h>

typedef struct PipeStream PipeStream;
typedef struct PipeStreamInterface PipeStreamInterface;

struct PipeStream {
  Stream stream;
  PipeStreamInterface *interface[0];
  intptr_t handle;
  bool ownsHandle;
};

struct PipeStreamInterface {
  StreamInterface streamInterface;

  PipeStream *(*initWithHandle)(PipeStream *self, intptr_t handle, uint32_t capabilities,
                                bool ownsHandle);
};

OBJECTIVELY_EXPORT Class *_PipeStream(void);
