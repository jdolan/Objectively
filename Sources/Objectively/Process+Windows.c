/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from the use of this software.
 */

#if defined(_WIN32)

#include <stdlib.h>
#include <string.h>

#include <Windows.h>

#include "File.h"
#include "Pipe.h"
#include "Process.h"
#include "String.h"

typedef struct {
  PROCESS_INFORMATION process;
} ProcessData;

extern void Process_ClosePipes(Process *self);

static bool createPipes(Process *self) {

  self->inputPipe = $(alloc(Pipe), init, false, true);
  self->outputPipe = $(alloc(Pipe), init, true, false);
  self->errorPipe = $(alloc(Pipe), init, true, false);
  if (!self->inputPipe || !self->outputPipe || !self->errorPipe) {
    Process_ClosePipes(self);
    return false;
  }

  return true;
}

static void appendBackslashes(String *string, size_t count) {
  while (count--) {
    $(string, appendCharacters, "\\");
  }
}

static String *commandLine(char * const *args) {

  String *string = $(alloc(String), init);
  if (!string) {
    return NULL;
  }

  for (size_t i = 0; args[i]; i++) {
    if (i) {
      $(string, appendCharacters, " ");
    }

    const char *arg = args[i];
    const bool quote = !arg[0] || strpbrk(arg, " \t\n\v\"") != NULL;
    if (quote) {
      $(string, appendCharacters, "\"");
    }

    size_t backslashes = 0;
    for (const char *c = arg; ; c++) {
      if (*c == '\\') {
        backslashes++;
        continue;
      }

      if (*c == '"') {
        appendBackslashes(string, backslashes * 2 + 1);
        $(string, appendCharacters, "\"");
      } else if (!*c) {
        appendBackslashes(string, backslashes * (quote ? 2 : 1));
        break;
      } else {
        appendBackslashes(string, backslashes);
        char character[] = { *c, '\0' };
        $(string, appendCharacters, character);
      }

      backslashes = 0;
    }

    if (quote) {
      $(string, appendCharacters, "\"");
    }
  }

  return string;
}

bool Process_Spawn(Process *self) {

  if (!createPipes(self)) {
    return false;
  }

  String *line = commandLine(self->args);
  if (!line) {
    Process_ClosePipes(self);
    return false;
  }

  STARTUPINFOEXA startup = {
    .StartupInfo = {
      .cb = sizeof(startup),
    },
  };
  SIZE_T attributeSize = 0;
  startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
  startup.StartupInfo.hStdInput = self->inputPipe->read->descriptor->handle;
  startup.StartupInfo.hStdOutput = self->outputPipe->write->descriptor->handle;
  startup.StartupInfo.hStdError = self->errorPipe->write->descriptor->handle;

  InitializeProcThreadAttributeList(NULL, 1, 0, &attributeSize);
  if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) {
    release(line);
    Process_ClosePipes(self);
    return false;
  }

  startup.lpAttributeList = HeapAlloc(GetProcessHeap(), 0, attributeSize);
  if (!startup.lpAttributeList ||
      !InitializeProcThreadAttributeList(startup.lpAttributeList, 1, 0, &attributeSize)) {
    if (startup.lpAttributeList) {
      HeapFree(GetProcessHeap(), 0, startup.lpAttributeList);
    }
    release(line);
    Process_ClosePipes(self);
    return false;
  }

  const HANDLE handles[] = {
    self->inputPipe->read->descriptor->handle,
    self->outputPipe->write->descriptor->handle,
    self->errorPipe->write->descriptor->handle,
  };
  if (!UpdateProcThreadAttribute(startup.lpAttributeList, 0,
                                 PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                 (void *) handles, sizeof(handles), NULL, NULL)) {
    DeleteProcThreadAttributeList(startup.lpAttributeList);
    HeapFree(GetProcessHeap(), 0, startup.lpAttributeList);
    release(line);
    Process_ClosePipes(self);
    return false;
  }

  ProcessData *data = calloc(1, sizeof(*data));
  if (!data) {
    DeleteProcThreadAttributeList(startup.lpAttributeList);
    HeapFree(GetProcessHeap(), 0, startup.lpAttributeList);
    release(line);
    Process_ClosePipes(self);
    return false;
  }

  PROCESS_INFORMATION process = { 0 };
  const BOOL created = CreateProcessA(NULL, line->chars, NULL, NULL, TRUE,
                                      EXTENDED_STARTUPINFO_PRESENT,
                                      NULL, NULL, &startup.StartupInfo, &process);

  DeleteProcThreadAttributeList(startup.lpAttributeList);
  HeapFree(GetProcessHeap(), 0, startup.lpAttributeList);
  release(line);

  if (!created) {
    free(data);
    Process_ClosePipes(self);
    return false;
  }

  CloseHandle(process.hThread);
  $(self->inputPipe, closeRead);
  $(self->outputPipe, closeWrite);
  $(self->errorPipe, closeWrite);

  data->process = process;
  self->data = data;
  self->pid = process.dwProcessId;
  return true;
}

bool Process_Kill(Process *self, bool force) {

  if (!force) {
    return false;
  }
  return TerminateProcess(((ProcessData *) self->data)->process.hProcess, 1) != 0;
}

bool Process_Wait(Process *self, bool block, int *exitCode) {

  ProcessData *data = self->data;
  const DWORD result = WaitForSingleObject(data->process.hProcess,
                                           block ? INFINITE : 0);
  if (result == WAIT_TIMEOUT) {
    return false;
  }

  DWORD code;
  if (result != WAIT_OBJECT_0 ||
      !GetExitCodeProcess(data->process.hProcess, &code)) {
    return false;
  }

  if (exitCode) {
    *exitCode = (int) code;
  }
  CloseHandle(data->process.hProcess);
  data->process.hProcess = NULL;
  return true;
}

#endif
