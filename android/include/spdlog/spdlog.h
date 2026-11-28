// SPDX-License-Identifier: GPL-2.0-or-later

/*
 * Android build: the part of spdlog that iptsd uses, writing to logcat.
 *
 * The Android tree has no spdlog, and a daemon started by init has no terminal anyway. Messages
 * are formatted with fmt (from libbase) and go to the log under the program's name. When stderr
 * is a terminal (running a tool from adb shell), they are printed there as well.
 */

#ifndef IPTSD_ANDROID_SPDLOG_SPDLOG_H
#define IPTSD_ANDROID_SPDLOG_SPDLOG_H

#include <android/log.h>
#include <fmt/format.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <unistd.h>
#include <utility>

namespace spdlog {

namespace level {

enum level_enum : int {
	trace,
	debug,
	info,
	warn,
	err,
	critical,
	off,
};

} // namespace level

namespace impl {

inline level::level_enum &threshold()
{
	static level::level_enum value = level::info;
	return value;
}

inline void write(const level::level_enum lvl, const std::string_view msg)
{
	static constexpr int priorities[] = {
		ANDROID_LOG_VERBOSE,
		ANDROID_LOG_DEBUG,
		ANDROID_LOG_INFO,
		ANDROID_LOG_WARN,
		ANDROID_LOG_ERROR,
		ANDROID_LOG_FATAL,
	};

	static constexpr std::string_view names[] = {
		"trace", "debug", "info", "warning", "error", "critical",
	};

	if (lvl < threshold() || lvl >= level::off)
		return;

	const std::string text {msg};
	__android_log_write(priorities[lvl], getprogname(), text.c_str());

	if (isatty(STDERR_FILENO))
		std::fprintf(stderr, "[%s] %s\n", names[lvl].data(), text.c_str());
}

} // namespace impl

inline void set_level(const level::level_enum lvl)
{
	impl::threshold() = lvl;
}

// logcat stamps every message with its own time and level.
inline void set_pattern(const std::string_view /* unused */)
{
}

#define IPTSD_ANDROID_SPDLOG_LEVEL(name, lvl)                                                      \
	template <class... Args>                                                                   \
	void name(fmt::format_string<Args...> format, Args &&...args)                              \
	{                                                                                          \
		impl::write(lvl, fmt::format(format, std::forward<Args>(args)...));                \
	}                                                                                          \
                                                                                                   \
	template <class T>                                                                         \
	void name(const T &msg)                                                                    \
	{                                                                                          \
		impl::write(lvl, fmt::format("{}", msg));                                          \
	}

IPTSD_ANDROID_SPDLOG_LEVEL(trace, level::trace)
IPTSD_ANDROID_SPDLOG_LEVEL(debug, level::debug)
IPTSD_ANDROID_SPDLOG_LEVEL(info, level::info)
IPTSD_ANDROID_SPDLOG_LEVEL(warn, level::warn)
IPTSD_ANDROID_SPDLOG_LEVEL(error, level::err)
IPTSD_ANDROID_SPDLOG_LEVEL(critical, level::critical)

#undef IPTSD_ANDROID_SPDLOG_LEVEL

} // namespace spdlog

#endif // IPTSD_ANDROID_SPDLOG_SPDLOG_H
