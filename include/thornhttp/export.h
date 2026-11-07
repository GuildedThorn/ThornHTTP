#ifndef THORNHTTP_EXPORT_H
#define THORNHTTP_EXPORT_H

/*
 * Symbol visibility for shared library builds.
 *
 * ThornHTTP depends on ThornLib for its portable compiler helpers, so the
 * attribute macros are available to every public header through this file.
 */

#include "thorn/core/attributes.h"

#ifdef THORNHTTP_STATIC_DEFINE
#  define THORNHTTP_API
#else
#  if defined(_WIN32) || defined(__CYGWIN__)
#    ifdef THORNHTTP_BUILDING_LIBRARY
#      define THORNHTTP_API __declspec(dllexport)
#    else
#      define THORNHTTP_API __declspec(dllimport)
#    endif
#  elif defined(__GNUC__) || defined(__clang__)
#    define THORNHTTP_API __attribute__((visibility("default")))
#  else
#    define THORNHTTP_API
#  endif
#endif

#endif /* THORNHTTP_EXPORT_H */
