#pragma once

#include <limits>
#include <string>
#include <string_view>
#include <windows.h>

namespace LockNote::Text
{
	// RichEdit exposes one CR per paragraph. Reuse the saved separators in
	// order, then continue with the last one for newly added paragraphs.
	class LineEndings
	{
		std::string_view remaining, last{ "\r\n" };

		std::string_view next()
		{
			const auto pos = remaining.find_first_of("\r\n");
			if (pos == std::string_view::npos)
			{
				remaining = {};
				return last;
			}
			remaining.remove_prefix(pos);
			last = remaining.substr(0, remaining.starts_with("\r\n") ? 2 : 1);
			remaining.remove_prefix(last.size());
			return last;
		}

	public:
		explicit LineEndings(std::string_view saved) : remaining(saved) {}

		void restore(std::string& crlf)
		{
			size_t read = 0, write = 0;
			while (read < crlf.size())
			{
				if (crlf[read] == '\r' && read + 1 < crlf.size() && crlf[read + 1] == '\n')
				{
					read += 2;
					for (char ch : next()) crlf[write++] = ch;
				}
				else crlf[write++] = crlf[read++];
			}
			SecureZeroMemory(crlf.data() + write, crlf.size() - write);
			crlf.resize(write);
		}

		bool fits(std::wstring_view raw, size_t limit)
		{
			if (raw.empty()) return true;
			if (raw.size() > limit || raw.size() > static_cast<size_t>((std::numeric_limits<int>::max)())) return false;
			const int bytes = ::WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, raw.data(),
				static_cast<int>(raw.size()), nullptr, 0, nullptr, nullptr);
			if (!bytes || static_cast<size_t>(bytes) > limit) return false;
			size_t total = bytes;
			for (wchar_t ch : raw)
				if (ch == L'\r' && next().size() == 2 && ++total > limit) return false;
			return true;
		}
	};

	inline std::wstring ToWide(std::string_view text, UINT codePage, DWORD flags)
	{
		if (text.empty() || text.size() > static_cast<size_t>((std::numeric_limits<int>::max)()))
			return {};
		const int length = static_cast<int>(text.size());
		const int count = ::MultiByteToWideChar(codePage, flags, text.data(), length, nullptr, 0);
		if (count <= 0)
			return {};

		std::wstring output(static_cast<size_t>(count), L'\0');
		if (::MultiByteToWideChar(codePage, flags, text.data(), length, output.data(), count) != count)
			return {};
		return output;
	}

	inline std::string ToUtf8(std::wstring_view text, DWORD flags, size_t byteLimit)
	{
		if (text.empty() || text.size() > static_cast<size_t>((std::numeric_limits<int>::max)()))
			return {};
		const int length = static_cast<int>(text.size());
		const int count = ::WideCharToMultiByte(CP_UTF8, flags, text.data(), length, nullptr, 0, nullptr, nullptr);
		if (count <= 0 || static_cast<size_t>(count) > byteLimit)
			return {};

		std::string output(static_cast<size_t>(count), '\0');
		if (::WideCharToMultiByte(CP_UTF8, flags, text.data(), length, output.data(), count, nullptr, nullptr) != count)
			return {};
		return output;
	}
}

inline std::string wstring_to_utf8(std::wstring_view text)
{
	return LockNote::Text::ToUtf8(text, 0, (std::numeric_limits<size_t>::max)());
}

inline std::string wchar_to_utf8(LPCWSTR text)
{
	return text ? wstring_to_utf8(text) : std::string{};
}

inline std::wstring utf8_to_wstring(std::string_view text)
{
	// A Win32 edit control cannot represent embedded NULs.
	if (text.find('\0') != std::string_view::npos)
		return {};
	return LockNote::Text::ToWide(text, CP_UTF8, 0);
}
