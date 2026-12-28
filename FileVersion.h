// LockNote 2 — Windows file identity and revision. GPL-2.0-or-later.
#pragma once

#include <windows.h>
#include <optional>
#include <string>

namespace Utils
{
	// Keep the path convention shared with already running 2.x editors.
	inline std::wstring InstanceName(std::wstring path)
	{
		for (auto& ch : path)
			if (ch == L'\\' || ch == L':') ch = L'_';
		return path;
	}

	struct FileVersion
	{
		DWORD volume, indexHigh, indexLow, sizeHigh, sizeLow, timeHigh, timeLow;
		bool operator==(const FileVersion&) const = default;
	};

	inline std::optional<FileVersion> ReadHandleVersion(HANDLE file, bool singleLink = false)
	{
		BY_HANDLE_FILE_INFORMATION info{};
		if (!::GetFileInformationByHandle(file, &info) || (singleLink && info.nNumberOfLinks != 1) ||
			(info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)))
		{
			return std::nullopt;
		}
		return FileVersion{ info.dwVolumeSerialNumber, info.nFileIndexHigh, info.nFileIndexLow,
			info.nFileSizeHigh, info.nFileSizeLow, info.ftLastWriteTime.dwHighDateTime, info.ftLastWriteTime.dwLowDateTime };
	}

	inline std::optional<FileVersion> ReadFileVersion(const std::wstring& path, bool singleLink = false)
	{
		const HANDLE file = ::CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
			OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
		if (file == INVALID_HANDLE_VALUE)
		{
			return std::nullopt;
		}
		const auto version = ReadHandleVersion(file, singleLink);
		::CloseHandle(file);
		return version;
	}
}
