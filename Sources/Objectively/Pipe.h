/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damages
 * arising from the use of this software.
 */

#pragma once

#include <Objectively/File.h>

typedef struct Pipe Pipe;
typedef struct PipeInterface PipeInterface;

/**
 * @brief An operating system pipe.
 * @details A Pipe owns a File for each endpoint. Use PipeStream to adapt one
 * endpoint to the Stream interface.
 * @extends Object
 * @ingroup FileIO
 */
struct Pipe {

  /**
   * @brief The superclass.
   */
  Object object;

  /**
   * @brief The interface type.
   * @protected
   */
  PipeInterface *interface[0];

  /**
   * @brief The read endpoint.
   * @ownership The Pipe owns this File.
   */
  File *read;

  /**
   * @brief The write endpoint.
   * @ownership The Pipe owns this File.
   */
  File *write;
};

/**
 * @brief The Pipe interface.
 */
struct PipeInterface {

  /**
   * @brief The superclass interface.
   */
  ObjectInterface objectInterface;

  /**
   * @fn void Pipe::close(Pipe *self)
   * @brief Closes both endpoints.
   * @param self The Pipe.
   * @memberof Pipe
   */
  void (*close)(Pipe *self);

  /**
   * @fn void Pipe::closeRead(Pipe *self)
   * @brief Closes the read endpoint.
   * @param self The Pipe.
   * @memberof Pipe
   */
  void (*closeRead)(Pipe *self);

  /**
   * @fn void Pipe::closeWrite(Pipe *self)
   * @brief Closes the write endpoint.
   * @param self The Pipe.
   * @memberof Pipe
   */
  void (*closeWrite)(Pipe *self);

  /**
   * @fn Pipe *Pipe::init(Pipe *self, bool readCloseOnExec,
   * bool writeCloseOnExec)
   * @brief Initializes a new operating system pipe.
   * @param self The Pipe.
   * @param readCloseOnExec If true, close the read endpoint on exec or spawn.
   * @param writeCloseOnExec If true, close the write endpoint on exec or spawn.
   * @return The initialized Pipe, or `NULL` on error.
   * @memberof Pipe
   */
  Pipe *(*init)(Pipe *self, bool readCloseOnExec, bool writeCloseOnExec);

  /**
   * @fn bool Pipe::isReadable(const Pipe *self)
   * @brief Checks whether the read endpoint is available.
   * @param self The Pipe.
   * @return `true` if the read endpoint is open, otherwise `false`.
   * @memberof Pipe
   */
  bool (*isReadable)(const Pipe *self);

  /**
   * @fn bool Pipe::isWritable(const Pipe *self)
   * @brief Checks whether the write endpoint is available.
   * @param self The Pipe.
   * @return `true` if the write endpoint is open, otherwise `false`.
   * @memberof Pipe
   */
  bool (*isWritable)(const Pipe *self);

};

/**
 * @fn Class *Pipe::_Pipe(void)
 * @brief The Pipe archetype.
 * @return The Pipe Class.
 * @memberof Pipe
 */
OBJECTIVELY_EXPORT Class *_Pipe(void);
