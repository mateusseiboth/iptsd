// SPDX-License-Identifier: GPL-2.0-or-later

/*
 * Android build: the part of CLI11 that iptsd and iptsd-check-device use.
 *
 * The Android tree has no CLI11. This supports positional options, "-s" / "--long" options
 * with a value ("--long=value" too), flags, required options, CLI::IsMember and -h / --help,
 * with the same CLI11_PARSE entry point. It is not a general command line parser.
 */

#ifndef IPTSD_ANDROID_CLI_CLI_HPP
#define IPTSD_ANDROID_CLI_CLI_HPP

#include <cstddef>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace CLI {

class ParseError : public std::runtime_error {
private:
	int m_code;

public:
	ParseError(const std::string &msg, const int code) : std::runtime_error {msg}, m_code {code}
	{
	}

	[[nodiscard]] int get_exit_code() const
	{
		return m_code;
	}
};

/*!
 * Checks or rewrites a value. Returns an error message, or an empty string when it is valid.
 */
using Validator = std::function<std::string(std::string &)>;

inline Validator IsMember(std::set<std::string> allowed)
{
	return [allowed = std::move(allowed)](std::string &value) -> std::string {
		if (allowed.count(value) != 0)
			return {};

		std::string list {};

		for (const std::string &item : allowed)
			list += (list.empty() ? "" : ", ") + item;

		return value + " not in {" + list + "}";
	};
}

class Option {
private:
	friend class App;

	std::vector<std::string> m_short {};
	std::vector<std::string> m_long {};
	std::string m_positional {};

	std::string m_description {};
	std::string m_type_name {"TEXT"};

	bool m_flag = false;
	bool m_required = false;
	bool m_seen = false;

	std::vector<Validator> m_validators {};
	std::function<void(const std::string &)> m_assign {};

public:
	Option(const std::string &names, std::function<void(const std::string &)> assign)
		: m_assign {std::move(assign)}
	{
		std::stringstream stream {names};
		std::string name {};

		while (std::getline(stream, name, ',')) {
			if (name.rfind("--", 0) == 0)
				m_long.push_back(name.substr(2));
			else if (name.rfind('-', 0) == 0)
				m_short.push_back(name.substr(1));
			else
				m_positional = name;
		}
	}

	Option *description(std::string text)
	{
		m_description = std::move(text);
		return this;
	}

	Option *type_name(std::string name)
	{
		m_type_name = std::move(name);
		return this;
	}

	Option *required(const bool value = true)
	{
		m_required = value;
		return this;
	}

	Option *transform(Validator validator)
	{
		m_validators.push_back(std::move(validator));
		return this;
	}

	Option *check(Validator validator)
	{
		return this->transform(std::move(validator));
	}

private:
	[[nodiscard]] std::string label() const
	{
		if (!m_positional.empty())
			return m_positional;

		return m_long.empty() ? "-" + m_short.front() : "--" + m_long.front();
	}

	[[nodiscard]] bool matches(const std::string &arg) const
	{
		for (const std::string &name : m_long) {
			if (arg == "--" + name)
				return true;
		}

		for (const std::string &name : m_short) {
			if (arg == "-" + name)
				return true;
		}

		return false;
	}

	void set(std::string value)
	{
		for (const Validator &validator : m_validators) {
			const std::string error = validator(value);

			if (!error.empty())
				throw ParseError {label() + ": " + error, 1};
		}

		m_assign(value);
		m_seen = true;
	}
};

class Formatter {
public:
	void column_width(const std::size_t /* unused */)
	{
	}
};

class App {
private:
	std::string m_description;
	std::vector<std::unique_ptr<Option>> m_options {};
	std::shared_ptr<Formatter> m_formatter = std::make_shared<Formatter>();

public:
	explicit App(std::string description) : m_description {std::move(description)}
	{
	}

	template <class T>
	Option *add_option(const std::string &names, T &target)
	{
		static_assert(std::is_constructible_v<T, std::string>,
		              "Only options that take a string-like value are supported");

		m_options.push_back(std::make_unique<Option>(
			names, [&target](const std::string &value) { target = T {value}; }));

		return m_options.back().get();
	}

	Option *add_flag(const std::string &names, bool &target)
	{
		m_options.push_back(std::make_unique<Option>(
			names, [&target](const std::string & /* unused */) { target = true; }));

		m_options.back()->m_flag = true;
		return m_options.back().get();
	}

	[[nodiscard]] std::shared_ptr<Formatter> get_formatter() const
	{
		return m_formatter;
	}

	void parse(const int argc, const char *const *argv)
	{
		std::vector<std::string> positionals {};
		bool only_positionals = false;

		for (int i = 1; i < argc; i++) {
			const std::string arg {argv[i]};

			if (only_positionals || arg.empty() || arg[0] != '-' || arg == "-") {
				positionals.push_back(arg);
				continue;
			}

			if (arg == "--") {
				only_positionals = true;
				continue;
			}

			if (arg == "-h" || arg == "--help")
				throw ParseError {this->help(argv[0]), 0};

			const std::string::size_type eq = arg.find('=');
			const std::string name = arg.substr(0, eq);

			Option *option = this->find(name);

			if (option == nullptr)
				throw ParseError {"The following argument was not expected: " + arg, 1};

			if (option->m_flag) {
				option->set({});
				continue;
			}

			if (eq != std::string::npos) {
				option->set(arg.substr(eq + 1));
				continue;
			}

			if (i + 1 >= argc)
				throw ParseError {name + " requires an argument", 1};

			option->set(argv[++i]);
		}

		this->assign_positionals(positionals);
		this->check_required();
	}

	int exit(const ParseError &e) const
	{
		std::fputs(e.what(), e.get_exit_code() == 0 ? stdout : stderr);
		std::fputs("\n", e.get_exit_code() == 0 ? stdout : stderr);

		if (e.get_exit_code() != 0)
			std::fputs("Run with --help for more information.\n", stderr);

		return e.get_exit_code();
	}

private:
	Option *find(const std::string &arg) const
	{
		for (const auto &option : m_options) {
			if (option->matches(arg))
				return option.get();
		}

		return nullptr;
	}

	void assign_positionals(const std::vector<std::string> &values) const
	{
		auto value = values.begin();

		for (const auto &option : m_options) {
			if (option->m_positional.empty() || value == values.end())
				continue;

			option->set(*value++);
		}

		if (value != values.end())
			throw ParseError {"The following argument was not expected: " + *value, 1};
	}

	void check_required() const
	{
		for (const auto &option : m_options) {
			if (option->m_required && !option->m_seen)
				throw ParseError {option->label() + " is required", 1};
		}
	}

	[[nodiscard]] std::string help(const std::string &program) const
	{
		std::string usage = m_description + "\nUsage: " + program + " [OPTIONS]";
		std::string options = "\nOptions:\n  -h,--help  Print this help message and exit\n";

		for (const auto &option : m_options) {
			if (!option->m_positional.empty()) {
				usage += " " + option->m_positional;
				options += "  " + option->m_positional + " " + option->m_type_name;
			} else {
				options += "  " + option->label();

				if (!option->m_flag)
					options += " " + option->m_type_name;
			}

			options += "  " + option->m_description + "\n";
		}

		return usage + "\n" + options;
	}
};

} // namespace CLI

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define CLI11_PARSE(app, ...)                                                                      \
	try {                                                                                      \
		(app).parse(__VA_ARGS__);                                                          \
	} catch (const CLI::ParseError &e) {                                                       \
		return (app).exit(e);                                                              \
	}

#endif // IPTSD_ANDROID_CLI_CLI_HPP
