#pragma once
#include <cstdio>
#ifdef __ANDROID__
#include <android/log.h>
#define EW_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "Enginewright", __VA_ARGS__)
#define EW_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "Enginewright", __VA_ARGS__)
#else
#define EW_LOGI(...) (std::fprintf(stderr, "[I] " __VA_ARGS__), std::fprintf(stderr, "\n"))
#define EW_LOGE(...) (std::fprintf(stderr, "[E] " __VA_ARGS__), std::fprintf(stderr, "\n"))
#endif
