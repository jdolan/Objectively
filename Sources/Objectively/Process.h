/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from the use of this software.
 */

#pragma once

#include <Objectively/Array.h>
#include <Objectively/Stream.h>
#include <Objectively/String.h>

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
   * @brief The owned, NULL-terminated process arguments.
   * @private
   */
  char **args;

  /**
   * @brief The native process state.
   * @private
   */
  ident data;

  /**
   * @brief The process exit code, or `-1` until the process is reaped.
   */
  int exitCode;

  /**
   * @brief The child's standard error stream.
   * @ownership The Process owns this stream.
   */
  Stream *error;

  /**
   * @brief The child's standard input stream.
   * @ownership The Process owns this stream.
   */
  Stream *input;

  /**
   * @brief Whether the child has been reaped.
   * @private
   */
  bool isWaited;

  /**
   * @brief The child's standard output stream.
   * @ownership The Process owns this stream.
   */
  Stream *output;
};

struct ProcessInterface {

  /**
   * @brief The superclass interface.
   */
  ObjectInterface objectInterface;

  /**
   * @fn Array *Process::arguments(const Process *self)
   * @brief Returns a copy of the process arguments.
   * @param self The Process.
   * @return A new Array of String objects, or `NULL` on error.
   * @memberof Process
   */
  Array *(*arguments)(const Process *self);

  /**
   * @fn String *Process::commandLine(const Process *self)
   * @brief Returns the process arguments serialized as a command line.
   * @param self The Process.
   * @return A new String, or `NULL` on error.
   * @memberof Process
   */
  String *(*commandLine)(const Process *self);

  /**
   * @fn Process *Process::initWithArguments(Process *self, const char * const *args)
   * @brief Initializes a Process with a copied argument vector.
   * @param self The Process.
   * @param args A non-empty, NULL-terminated argument vector.
   * @remarks The child is started before this method returns. If the child
   * cannot be started, the initializer returns `NULL`.
   * @remarks The child's standard streams are always redirected to `input`,
   * `output`, and `error`. Callers must consume or close the readable streams
   * to prevent the child from blocking when the pipe buffers fill.
   * @return The initialized Process, or `NULL` on error.
   * @memberof Process
   */
  Process *(*initWithArguments)(Process *self, const char * const *args);

  /**
   * @fn bool Process::isRunning(const Process *self)
   * @brief Checks whether the child is started and has not exited.
   * @param self The Process.
   * @return `true` while the child is running, otherwise `false`.
   * @memberof Process
   */
  bool (*isRunning)(const Process *self);

  /**
   * @fn bool Process::kill(Process *self, bool force)
   * @brief Terminates the child.
   * @param self The Process.
   * @param force If true, terminate immediately; otherwise request graceful termination.
   * @remarks Windows does not provide a graceful termination request through
   * this interface, so `false` returns `false` without terminating the child.
   * @return `true` if the termination request was sent, otherwise `false`.
   * @memberof Process
   */
  bool (*kill)(Process *self, bool force);

  /**
   * @fn bool Process::wait(Process *self, bool block, int *exitCode)
   * @brief Reaps the child process.
   * @param self The Process.
   * @param block If true, wait until the child exits; otherwise return immediately
   * while it is still running.
   * @param exitCode Receives the exit code when non-NULL and the child has exited.
   * @return `true` when the child has exited and has been reaped, otherwise `false`.
   * @remarks A non-blocking wait returns `false` while the child is still
   * running or when the operating system reports a wait error. Once reaped,
   * subsequent calls return `true` and may return the stored exit code.
   * @memberof Process
   */
  bool (*wait)(Process *self, bool block, int *exitCode);
};

OBJECTIVELY_EXPORT Class *_Process(void);
