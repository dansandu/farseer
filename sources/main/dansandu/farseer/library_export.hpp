#pragma once
#if defined(_WIN32)
#if defined(DANSANDU_FARSEER_BUILDING)
#define DANSANDU_FARSEER_EXPORT __declspec(dllexport)
#else
#define DANSANDU_FARSEER_EXPORT __declspec(dllimport)
#endif
#else
#define DANSANDU_FARSEER_EXPORT __attribute__((visibility("default")))
#endif
