/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from the use of this software.
 */

#pragma once

#include <Objectively/Stream.h>

typedef struct Process Process;
typedef struct ProcessInterface ProcessInterface;

struct Process {
  Object object;
  ProcessInterface *interface[0];
  char **arguments;
  ident data;
  int exitCode;
  Stream *error;
  Stream *input;
  bool isStarted;
  bool isWaited;
  Stream *output;
  bool pipeStdio;
};

struct ProcessInterface {
  ObjectInterface objectInterface;

  int (*exitCode)(const Process *self);
  Process *(*initWithArguments)(Process *self, const char * const *arguments, bool pipeStdio);
  bool (*isRunning)(const Process *self);
  bool (*kill)(Process *self, bool force);
  bool (*start)(Process *self);
  bool (*wait)(Process *self, bool block, int *exitCode);
};

OBJECTIVELY_EXPORT Class *_Process(void);
