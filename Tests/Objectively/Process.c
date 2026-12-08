/*
 * Objectively: Ultra-lightweight object oriented framework for GNU C.
 * Copyright (C) 2014 Jay Dolan <jay@jaydolan.com>
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damage
 * arising from the use of this software.
 */

#include <check.h>
#include <string.h>

#if !defined(_WIN32)
 #include <unistd.h>
#endif

#include "Objectively.h"

START_TEST(pipes) {

#if defined(_WIN32)
  const char *args[] = { "cmd.exe", "/c", "more", NULL };
#else
  const char *args[] = { "/bin/cat", NULL };
#endif
  Process *process = $(alloc(Process), initWithArguments, args);
  ck_assert_ptr_ne(NULL, process);

  Array *arguments = $(process, arguments);
  ck_assert_ptr_ne(NULL, arguments);
  ck_assert_int_eq((sizeof(args) / sizeof(*args)) - 1, arguments->count);
  String *firstArgument = $(arguments, objectAtIndex, 0);
  ck_assert_str_eq(args[0], firstArgument->chars);
  release(arguments);

  String *commandLine = $(process, commandLine);
  ck_assert_ptr_ne(NULL, commandLine);
  ck_assert(commandLine->length);
  release(commandLine);

  ck_assert($(process, isRunning));

  const char *message = "process stream";
  ck_assert_int_eq(strlen(message), $(process->input, write, message, strlen(message)));
  ck_assert($(process->input, flush));
  $(process->input, close);

  Data *data = $$(Data, dataWithStream, process->output);
  ck_assert_ptr_ne(NULL, data);
  ck_assert_int_eq(strlen(message), data->length);
  ck_assert_mem_eq(message, data->bytes, data->length);

  int exitCode = -1;
  ck_assert($(process, wait, true, &exitCode));
  ck_assert_int_eq(0, exitCode);

  release(data);
  release(process);
} END_TEST

START_TEST(exitCode) {

#if defined(_WIN32)
  const char *args[] = { "cmd.exe", "/c", "exit", "42", NULL };
#else
  const char *args[] = { "/bin/sh", "-c", "exit 42", NULL };
#endif
  Process *process = $(alloc(Process), initWithArguments, args);
  ck_assert_ptr_ne(NULL, process);

  int exitCode = -1;
  ck_assert($(process, wait, true, &exitCode));
  ck_assert_int_eq(42, exitCode);
  ck_assert_int_eq(42, process->exitCode);
  release(process);
} END_TEST

START_TEST(initFailure) {

#if defined(_WIN32)
  const char *args[] = { "Objectively_Process_Does_Not_Exist_6C6A", NULL };
#else
  const char *args[] = { "/Objectively_Process_Does_Not_Exist_6C6A", NULL };
#endif
  Process *process = $(alloc(Process), initWithArguments, args);
  ck_assert_ptr_eq(NULL, process);
} END_TEST

START_TEST(killProcess) {

#if defined(_WIN32)
  const char *args[] = { "cmd.exe", "/c", "more", NULL };
#else
  const char *args[] = { "/bin/cat", NULL };
#endif
  Process *process = $(alloc(Process), initWithArguments, args);
  ck_assert_ptr_ne(NULL, process);
  ck_assert($(process, isRunning));
  ck_assert($(process, kill, true));

  int exitCode = 0;
  ck_assert($(process, wait, true, &exitCode));
  ck_assert(exitCode != 0);

  ck_assert_int_eq(0, $(process->input, write, "x", 1));
  ck_assert_int_eq(StreamStatusError, process->input->status);

  release(process);
} END_TEST

int main(void) {

  TCase *tcase = tcase_create("Process");
  tcase_add_test(tcase, pipes);
  tcase_add_test(tcase, exitCode);
  tcase_add_test(tcase, initFailure);
  tcase_add_test(tcase, killProcess);

  Suite *suite = suite_create("Process");
  suite_add_tcase(suite, tcase);

  SRunner *runner = srunner_create(suite);
  srunner_run_all(runner, CK_VERBOSE);
  int failed = srunner_ntests_failed(runner);
  srunner_free(runner);

  return failed;
}
