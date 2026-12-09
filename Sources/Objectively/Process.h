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

/**
 * @file
 * @brief Child process management.
 */

/**
 * @defgroup Processes Processes
 * @brief Child process management and standard I/O.
 */

typedef struct Process Process;
typedef struct ProcessInterface ProcessInterface;

/**
 * @brief A portable operating system process identifier.
 */
typedef uint64_t Pid;

/**
 * @brief A child process with redirected standard I/O streams.
 * @extends Object
 * @ingroup Processes
 */
struct Process {

  /**
   * @brief The superclass.
   */
  Object object;

  /**
   * @brief The interface type.
   * @protected
   */
  ProcessInterface *interface[0];

  /**
   * @brief The native process handle (Windows only).
   * @private
   */
  ident handle;

  /**
   * @brief The operating system process identifier.
   */
  Pid pid;

  /**
   * @brief The process exit code, or the negated signal number if a signal
   * terminated the child, valid once Process::wait returns `true`.
   */
  int exitCode;

  /**
   * @brief The child's standard input stream.
   * @ownership The Process owns this stream.
   */
  Stream *input;

  /**
   * @brief The child's standard output stream.
   * @ownership The Process owns this stream.
   */
  Stream *output;

  /**
   * @brief The child's standard error stream.
   * @ownership The Process owns this stream.
   */
  Stream *error;

  /**
   * @brief Whether the child has been reaped.
   * @private
   */
  bool didWait;
};

struct ProcessInterface {

  /**
   * @brief The superclass interface.
   */
  ObjectInterface objectInterface;

  /**
   * @fn Process *Process::initWithArguments(Process *self, const char * const *args)
   * @brief Initializes a Process, starting the child.
   * @param self The Process.
   * @param args A non-empty, NULL-terminated argument vector. The first
   * argument names the program, which is resolved through `PATH`.
   * @remarks The child's standard streams are always redirected to `input`,
   * `output`, and `error`. Callers must consume or close the readable streams
   * to prevent the child from blocking when the pipe buffers fill.
   * @return The initialized Process, or `NULL` if the child could not be started.
   * @memberof Process
   */
  Process *(*initWithArguments)(Process *self, const char * const *args);

  /**
   * @fn bool Process::isRunning(const Process *self)
   * @brief Checks whether the child has not yet exited.
   * @param self The Process.
   * @return `true` while the child is running, otherwise `false`.
   * @memberof Process
   */
  bool (*isRunning)(const Process *self);

  /**
   * @fn bool Process::kill(Process *self)
   * @brief Terminates the child immediately.
   * @param self The Process.
   * @return `true` if the child was signaled, otherwise `false`.
   * @memberof Process
   */
  bool (*kill)(Process *self);

  /**
   * @fn bool Process::wait(Process *self, bool block)
   * @brief Reaps the child, storing its exit code in `exitCode`.
   * @param self The Process.
   * @param block If true, wait until the child exits; otherwise return
   * immediately while it is still running.
   * @return `true` once the child has exited and been reaped, otherwise `false`.
   * @memberof Process
   */
  bool (*wait)(Process *self, bool block);
};

OBJECTIVELY_EXPORT Class *_Process(void);
