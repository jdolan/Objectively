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

START_TEST(process_pipes) {

#if defined(_WIN32)
  const char *arguments[] = { "cmd.exe", "/c", "more", NULL };
#else
  const char *arguments[] = { "/bin/cat", NULL };
#endif
  Process *process = $(alloc(Process), initWithArguments, arguments);
  ck_assert_ptr_ne(NULL, process);

  Array *processArguments = $(process, arguments);
  ck_assert_ptr_ne(NULL, processArguments);
  ck_assert_int_eq((sizeof(arguments) / sizeof(*arguments)) - 1,
                   processArguments->count);
  String *firstArgument = $(processArguments, objectAtIndex, 0);
  ck_assert_str_eq(arguments[0], firstArgument->chars);
  release(processArguments);

  String *line = $(process, commandLine);
  ck_assert_ptr_ne(NULL, line);
  ck_assert(line->length);
  release(line);

  ck_assert($(process, isRunning));

  const char *message = "process stream";
  ck_assert_int_eq(strlen(message),
                   $(process->input, write, message, strlen(message)));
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

START_TEST(process_exit_code) {

#if defined(_WIN32)
  const char *arguments[] = { "cmd.exe", "/c", "exit", "42", NULL };
#else
  const char *arguments[] = { "/bin/sh", "-c", "exit 42", NULL };
#endif
  Process *process = $(alloc(Process), initWithArguments, arguments);
  ck_assert_ptr_ne(NULL, process);

  int exitCode = -1;
  ck_assert($(process, wait, true, &exitCode));
  ck_assert_int_eq(42, exitCode);
  ck_assert_int_eq(42, process->exitCode);
  release(process);
} END_TEST

START_TEST(process_launch_failure) {

#if defined(_WIN32)
  const char *arguments[] = { "Objectively_Process_Does_Not_Exist_6C6A", NULL };
#else
  const char *arguments[] = { "/Objectively_Process_Does_Not_Exist_6C6A", NULL };
#endif
  Process *process = $(alloc(Process), initWithArguments, arguments);
  ck_assert_ptr_eq(NULL, process);
} END_TEST

START_TEST(process_kill) {

#if defined(_WIN32)
  const char *arguments[] = { "cmd.exe", "/c", "more", NULL };
#else
  const char *arguments[] = { "/bin/cat", NULL };
#endif
  Process *process = $(alloc(Process), initWithArguments, arguments);
  ck_assert_ptr_ne(NULL, process);
  ck_assert($(process, isRunning));
  ck_assert($(process, kill, true));

  int exitCode = -1;
  ck_assert($(process, wait, true, &exitCode));
  ck_assert(exitCode != 0);

  ck_assert_int_eq(0, $(process->input, write, "x", 1));
  ck_assert_int_eq(StreamStatusError, process->input->status);

  release(process);
} END_TEST

START_TEST(process_closes_inherited_pipes) {

#if defined(_WIN32)
  return;
#else
  const char *catArguments[] = { "/bin/cat", NULL };
  const char *sleepArguments[] = { "/bin/sleep", "1", NULL };

  Process *cat = $(alloc(Process), initWithArguments, catArguments);
  Process *sleep = $(alloc(Process), initWithArguments, sleepArguments);
  ck_assert_ptr_ne(NULL, cat);
  ck_assert_ptr_ne(NULL, sleep);

  $(cat->input, close);

  int exitCode = -1;
  bool exited = false;
  for (int32_t i = 0; i < 100 && !exited; i++) {
    exited = $(cat, wait, false, &exitCode);
    if (!exited) {
      usleep(10000);
    }
  }

  ck_assert(exited);
  ck_assert_int_eq(0, exitCode);

  $(sleep, kill, true);
  ck_assert($(sleep, wait, true, NULL));
  release(sleep);
  release(cat);
#endif
} END_TEST

int main(void) {

  TCase *tcase = tcase_create("Process");
  tcase_add_test(tcase, process_pipes);
  tcase_add_test(tcase, process_exit_code);
  tcase_add_test(tcase, process_launch_failure);
  tcase_add_test(tcase, process_kill);
  tcase_add_test(tcase, process_closes_inherited_pipes);

  Suite *suite = suite_create("Process");
  suite_add_tcase(suite, tcase);

  SRunner *runner = srunner_create(suite);
  srunner_run_all(runner, CK_VERBOSE);
  int failed = srunner_ntests_failed(runner);
  srunner_free(runner);

  return failed;
}
