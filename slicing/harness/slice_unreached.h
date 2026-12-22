/* Marks a function that the sliced test does not execute; reaching it reports the function and ends the program. */
#ifndef SLICE_UNREACHED_H
#define SLICE_UNREACHED_H
#ifdef __cplusplus
extern "C"
#endif
__attribute__((noreturn)) void slice_unreached(const char *function);
#endif
