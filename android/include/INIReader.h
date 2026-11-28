// SPDX-License-Identifier: GPL-2.0-or-later

/*
 * Android build: the part of inih's INIReader that iptsd uses.
 *
 * The Android tree has no inih. This parser reads the files iptsd ships and documents the way
 * inih's defaults do:
 *
 *  - "[section]" lines and "name = value" or "name: value" pairs, blanks around them ignored;
 *  - lines starting with ';' or '#' are comments, and so is ';' after a blank inside a line;
 *  - section and option names are case insensitive;
 *  - numbers go through strtol / strtod with base 0, so "0x1B96" is hex;
 *  - booleans are true/yes/on/1 or false/no/off/0, in any case.
 *
 * It does not join multi-line values: an option given twice keeps the last value.
 * ParseError() is 0 on success, -1 when the file cannot be opened, or the first bad line.
 */

#ifndef IPTSD_ANDROID_INIREADER_H
#define IPTSD_ANDROID_INIREADER_H

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>

class INIReader {
private:
	int m_error = 0;
	std::map<std::string, std::string> m_values {};

public:
	explicit INIReader(const std::string &filename)
	{
		std::ifstream file {filename};

		if (!file) {
			m_error = -1;
			return;
		}

		std::string section {};
		std::string line {};
		int number = 0;

		while (std::getline(file, line)) {
			number++;

			if (number == 1 && line.rfind("\xEF\xBB\xBF", 0) == 0)
				line.erase(0, 3);

			if (!parse_line(strip(line), section) && m_error == 0)
				m_error = number;
		}
	}

	[[nodiscard]] int ParseError() const
	{
		return m_error;
	}

	[[nodiscard]] std::string Get(const std::string &section,
	                              const std::string &name,
	                              const std::string &default_value) const
	{
		const auto it = m_values.find(make_key(section, name));
		return it == m_values.end() ? default_value : it->second;
	}

	[[nodiscard]] std::string GetString(const std::string &section,
	                                    const std::string &name,
	                                    const std::string &default_value) const
	{
		const std::string value = Get(section, name, "");
		return value.empty() ? default_value : value;
	}

	[[nodiscard]] long GetInteger(const std::string &section,
	                              const std::string &name,
	                              const long default_value) const
	{
		const std::string value = Get(section, name, "");
		char *end = nullptr;

		const long n = std::strtol(value.c_str(), &end, 0);
		return end > value.c_str() ? n : default_value;
	}

	[[nodiscard]] double GetReal(const std::string &section,
	                             const std::string &name,
	                             const double default_value) const
	{
		const std::string value = Get(section, name, "");
		char *end = nullptr;

		const double n = std::strtod(value.c_str(), &end);
		return end > value.c_str() ? n : default_value;
	}

	[[nodiscard]] bool GetBoolean(const std::string &section,
	                              const std::string &name,
	                              const bool default_value) const
	{
		const std::string value = lower(Get(section, name, ""));

		if (value == "true" || value == "yes" || value == "on" || value == "1")
			return true;

		if (value == "false" || value == "no" || value == "off" || value == "0")
			return false;

		return default_value;
	}

private:
	/*!
	 * Reads one stripped line into m_values.
	 *
	 * @return Whether the line was valid.
	 */
	bool parse_line(const std::string &line, std::string &section)
	{
		if (line.empty() || line[0] == ';' || line[0] == '#')
			return true;

		if (line[0] == '[') {
			const std::string::size_type end = line.find(']');

			if (end == std::string::npos)
				return false;

			section = strip(line.substr(1, end - 1));
			return true;
		}

		const std::string::size_type sep = line.find_first_of("=:");

		if (sep == std::string::npos)
			return false;

		const std::string name = strip(line.substr(0, sep));
		m_values[make_key(section, name)] = strip(without_comment(line.substr(sep + 1)));

		return true;
	}

	static std::string without_comment(const std::string &value)
	{
		for (std::string::size_type i = 1; i < value.size(); i++) {
			const auto before = static_cast<unsigned char>(value[i - 1]);

			if (value[i] == ';' && std::isspace(before))
				return value.substr(0, i);
		}

		return value;
	}

	static std::string strip(const std::string &text)
	{
		const auto is_space = [](const char c) {
			return std::isspace(static_cast<unsigned char>(c)) != 0;
		};

		const auto first = std::find_if_not(text.begin(), text.end(), is_space);
		const auto last = std::find_if_not(text.rbegin(), text.rend(), is_space).base();

		return first < last ? std::string {first, last} : std::string {};
	}

	static std::string lower(std::string text)
	{
		std::transform(text.begin(), text.end(), text.begin(), [](const char c) {
			return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		});

		return text;
	}

	static std::string make_key(const std::string &section, const std::string &name)
	{
		return lower(section + "=" + name);
	}
};

#endif // IPTSD_ANDROID_INIREADER_H
