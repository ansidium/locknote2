#pragma once

#include <limits>
#include <string>
#include <string_view>
#include <windows.h>

namespace LockNote::Text
{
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
