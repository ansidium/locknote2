// Steganos LockNote - self-modifying encrypted notepad
// Copyright (C) 2006-2010 Steganos GmbH
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 2 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA

#pragma once

#include "utf8unicode.h"
#include "src/LockNote.Core/LockNoteCore.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "cryptopp/misc.h"

std::string GetPasswordDlg(HWND hWnd = nullptr);
std::string GetPasswordDlg(HWND hWnd, bool useDarkTheme);
std::string GetNewPasswordDlg(HWND hWnd = nullptr);
std::string GetNewPasswordDlg(HWND hWnd, bool useDarkTheme);

typedef struct wintraits_t
{
	int m_nWindowSizeX{};
	int m_nWindowSizeY{};
	int m_nFontSize{};
	int m_nLangId{};
	int m_nKdfMode{};
	int m_nThemeMode{};
	std::string m_strFontName;
} LOCKNOTEWINTRAITS, *LPLOCKNOTEWINTRAITS;

namespace Utils
{
	using namespace CryptoPP;

	inline HMODULE GetModuleHandle(void)
	{
		return ::GetModuleHandle(nullptr);
	}

	inline std::wstring WSTR(UINT nResourceID);
	inline bool DecryptString(const std::string& strEncryptedData, const std::string& strPassword, std::string& strText);

	inline std::string STR(UINT nResourceID)
	{
		return wstring_to_utf8(WSTR(nResourceID));
	}

	inline std::wstring WSTR(UINT nResourceID)
	{
		const wchar_t* resource = nullptr;
		const int length = ::LoadStringW(GetModuleHandle(), nResourceID, reinterpret_cast<LPWSTR>(&resource), 0);
		return length > 0 ? std::wstring(resource, static_cast<size_t>(length)) : std::wstring{};
	}

	inline int MessageBox(HWND hWnd, const std::wstring& text, UINT uType)
	{
		return ::MessageBox(hWnd, text.c_str(), WSTR(IDR_MAINFRAME).c_str(), uType);
	}

	inline std::string Quote(const std::string& strText)
	{
		return std::string("\"") + strText + std::string("\"");
	}

	// lower a std::string. from https://en.cppreference.com/w/cpp/string/byte/tolower
	inline std::string str_tolower(std::string s)
	{
		std::transform(s.begin(), s.end(), s.begin(),
			[](unsigned char c) { return static_cast<unsigned char>(std::tolower(c)); }
		);
		return s;
	}

	inline bool HasExtension(const std::string& path, const std::string& extension)
	{
		if (path.size() < extension.size())
		{
			return false;
		}

		const std::string pathExtension = str_tolower(path.substr(path.size() - extension.size()));
		return pathExtension == str_tolower(extension);
	}

	inline bool TryParseInt(const std::string& value, int& out)
	{
		if (value.empty())
		{
			return false;
		}

		out = 0;
		const char* begin = value.data();
		const char* end = value.data() + value.size();
		const auto [parsedUntil, ec] = std::from_chars(begin, end, out);
		return ec == std::errc{} && parsedUntil == end;
	}

		inline AESLayer::KdfMode ParseKdfModeValue(const int value)
		{
			return value == static_cast<int>(AESLayer::KdfMode::Pbkdf2Sha256)
				? AESLayer::KdfMode::Pbkdf2Sha256
				: AESLayer::KdfMode::Scrypt;
		}

		inline bool ConstantTimeEquals(const std::string_view lhs, const std::string_view rhs)
		{
			if (lhs.size() != rhs.size())
			{
				return false;
			}
			return VerifyBufsEqual(
				reinterpret_cast<const byte*>(lhs.data()),
				reinterpret_cast<const byte*>(rhs.data()),
				lhs.size());
		}

	inline bool WriteNoteResources(const std::wstring& path, const std::string& payload, const LOCKNOTEWINTRAITS* settings)
	{
		HANDLE update = ::BeginUpdateResourceW(path.c_str(), FALSE);
		if (!update)
		{
			return false;
		}
		const auto write = [update](LPCWSTR type, LPCWSTR name, const std::string& value)
		{
			return value.size() < MAXDWORD && ::UpdateResourceW(update, type, name,
				MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL), const_cast<char*>(value.c_str()),
				static_cast<DWORD>(value.size() + 1));
		};

		bool ok = write(L"PAYLOAD", L"CONTENT", payload);
		if (ok && settings)
		{
			const auto info = [&write](LPCWSTR name, int value) { return write(L"INFORMATION", name, std::to_string(value)); };
			ok = info(L"SIZEX", settings->m_nWindowSizeX) &&
				info(L"SIZEY", settings->m_nWindowSizeY) &&
				info(L"FONTSIZE", settings->m_nFontSize) &&
				write(L"INFORMATION", L"TYPEFACE", settings->m_strFontName) &&
				info(L"KDFMODE", settings->m_nKdfMode) &&
				info(L"THEMEMODE", settings->m_nThemeMode) &&
				info(L"LANGID", settings->m_nLangId);
		}
		return ::EndUpdateResourceW(update, !ok) && ok;
	}

	inline bool LoadResource(const std::string& strResourceName, const std::string& strResourceSection, std::vector<unsigned char>& arrayBuffer, HMODULE hModule = GetModuleHandle())
	{
		bool bResult = false;
		HRSRC hResInfo = ::FindResourceA(hModule, strResourceName.c_str(), strResourceSection.c_str());
		if (hResInfo)
		{
			DWORD dwSize = ::SizeofResource(hModule, hResInfo);
			HGLOBAL hRes = ::LoadResource(hModule, hResInfo);
			if (hRes && dwSize)
			{
				void* pData = ::LockResource(hRes);
				if (pData)
				{
					arrayBuffer.resize(dwSize, 0);
					std::memcpy(arrayBuffer.data(), pData, dwSize);
					bResult = true;
				}
			}
		}
		return bResult;
	}

	inline bool LoadResource(const std::string& strResourceName, const std::string& strResourceSection, std::string& strText, HMODULE hModule = GetModuleHandle())
	{
		bool bResult = false;
		std::vector<unsigned char> arrayBuffer;
		bResult = LoadResource(strResourceName, strResourceSection, arrayBuffer, hModule);
		if (bResult)
		{
			if (arrayBuffer.empty())
			{
				strText.clear();
				return true;
			}

			arrayBuffer.back() = '\0';
			strText = reinterpret_cast<char*>(arrayBuffer.data());
		}
		return bResult;
	}

	inline bool ReadWholeFile(const std::wstring& path, std::string& text)
	{
		text.clear();
		FILE* f = nullptr;
		const errno_t err = _wfopen_s(&f, path.c_str(), L"rb");
		if (err != 0 || f == nullptr)
		{
			return false;
		}

		if (_fseeki64(f, 0, SEEK_END) != 0)
		{
			fclose(f);
			return false;
		}

		const __int64 fileSize = _ftelli64(f);
		if (fileSize < 0 || fileSize > static_cast<__int64>(LockNote::Core::CryptoService::MaxSupportedPlaintextBytes()) || _fseeki64(f, 0, SEEK_SET) != 0)
		{
			fclose(f);
			return false;
		}

		text.resize(static_cast<size_t>(fileSize), '\0');
		if (fileSize > 0)
		{
			const size_t readCount = fread(text.data(), sizeof(char), text.size(), f);
			if (readCount != text.size())
			{
				fclose(f);
				return false;
			}
		}

		fclose(f);
		return true;
	}

	inline bool WriteWholeFileWithFlush(const std::wstring& path, const std::string& text)
	{
		HANDLE hFile = ::CreateFileW(
			path.c_str(),
			GENERIC_WRITE,
			0,
			nullptr,
			CREATE_ALWAYS,
			FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN,
			nullptr);
		if (hFile == INVALID_HANDLE_VALUE)
		{
			return false;
		}

		bool result = true;
		size_t remaining = text.size();
		const char* cursor = text.data();
		while (remaining > 0)
		{
			const DWORD chunk = static_cast<DWORD>((std::min)(remaining, static_cast<size_t>((std::numeric_limits<DWORD>::max)())));
			DWORD written = 0;
			if (!::WriteFile(hFile, cursor, chunk, &written, nullptr) || written != chunk)
			{
				result = false;
				break;
			}
			cursor += written;
			remaining -= written;
		}
		if (result && !::FlushFileBuffers(hFile))
		{
			result = false;
		}
		if (!::CloseHandle(hFile))
		{
			result = false;
		}
		return result;
	}

	inline bool GetFullPathAndDirectory(const std::wstring& targetPath, std::wstring& targetFullPath, std::wstring& targetDirectory)
	{
		std::array<wchar_t, MAX_PATH> targetFullPathBuffer{};
		const DWORD targetFullPathLength = ::GetFullPathNameW(
			targetPath.c_str(),
			static_cast<DWORD>(targetFullPathBuffer.size()),
			targetFullPathBuffer.data(),
			nullptr);
		if (targetFullPathLength == 0 || targetFullPathLength >= targetFullPathBuffer.size())
		{
			return false;
		}

		targetFullPath = targetFullPathBuffer.data();
		targetDirectory = targetFullPath;
		const size_t slashPos = targetDirectory.find_last_of(L"\\/");
		if (slashPos == std::wstring::npos)
		{
			return false;
		}
		targetDirectory.resize(slashPos + 1);
		return true;
	}

	inline bool CreateTempSiblingPath(const std::wstring& targetDirectory, std::wstring& tempPath)
	{
		std::array<wchar_t, MAX_PATH> tempTargetPath{};
		if (::GetTempFileNameW(targetDirectory.c_str(), L"LNT", 0, tempTargetPath.data()) == 0)
		{
			return false;
		}
		tempPath = tempTargetPath.data();
		return true;
	}

	inline bool ReplaceFileWithTemp(const std::wstring& tempPath, const std::wstring& targetFullPath)
	{
		return ::MoveFileExW(
			tempPath.c_str(),
			targetFullPath.c_str(),
			MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) ? true : false;
	}

	inline bool VerifyExecutablePayloadRoundtrip(const std::wstring& tempPath, const std::string& expectedEncryptedData, const std::string& password, const std::string& expectedText)
	{
		HMODULE hTempModule = ::LoadLibraryExW(tempPath.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
		if (hTempModule == nullptr)
		{
			return false;
		}

		std::string actualEncryptedData;
		const bool loaded = LoadResource("CONTENT", "PAYLOAD", actualEncryptedData, hTempModule);
		::FreeLibrary(hTempModule);
		if (!loaded || actualEncryptedData != expectedEncryptedData)
		{
			return false;
		}

		if (expectedEncryptedData.empty())
		{
			return expectedText.empty();
		}

		std::string decryptedText;
		const bool matches = DecryptString(actualEncryptedData, password, decryptedText) && decryptedText == expectedText;
		SecureWipeBuffer(decryptedText.data(), decryptedText.size());
		return matches;
	}

	inline bool DecryptString(const std::string& encrypted, const std::string& password, std::string& text)
	{
		auto result = LockNote::Core::CryptoService::DecryptFromHex(encrypted, password);
		text = std::move(result.value);
		return result.succeeded;
	}

	struct FileVersion
	{
		DWORD volume, indexHigh, indexLow, sizeHigh, sizeLow, timeHigh, timeLow;
		bool operator==(const FileVersion&) const = default;
	};

	inline std::optional<FileVersion> ReadFileVersion(const std::wstring& path)
	{
		const HANDLE file = ::CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
			OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
		if (file == INVALID_HANDLE_VALUE)
		{
			return std::nullopt;
		}
		BY_HANDLE_FILE_INFORMATION info{};
		const BOOL ok = ::GetFileInformationByHandle(file, &info);
		::CloseHandle(file);
		if (!ok || (info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)))
		{
			return std::nullopt;
		}
		return FileVersion{ info.dwVolumeSerialNumber, info.nFileIndexHigh, info.nFileIndexLow,
			info.nFileSizeHigh, info.nFileSizeLow, info.ftLastWriteTime.dwHighDateTime, info.ftLastWriteTime.dwLowDateTime };
	}

	// The first successful save retires the image Windows still maps for
	// this process. Keep a handle to that exact file, never a path for deletion.
	inline ATL::CHandle retiredImage;

	// Publish only the verified sibling of the current document. Existing image
	// mappings stay valid. Unsupported filesystems leave the editor open for Save a Copy.
	inline bool ReplaceRunningDocument(const std::wstring& tempPath, const std::wstring& target,
		const std::optional<FileVersion>& expected)
	{
		if (!expected || ReadFileVersion(target) != expected ||
			(::GetFileAttributesW(target.c_str()) & FILE_ATTRIBUTE_READONLY))
		{
			return false;
		}

		const HANDLE file = ::CreateFileW(tempPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
			nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (file == INVALID_HANDLE_VALUE)
		{
			return false;
		}
		const bool flushed = ::FlushFileBuffers(file) != FALSE;
		::CloseHandle(file);
		if (!flushed)
		{
			return false;
		}
		if (retiredImage.m_h != nullptr)
		{
			// Later saves replace a regular file, not a mapped executable.
			return ::ReplaceFileW(target.c_str(), tempPath.c_str(), nullptr, 0, nullptr, nullptr) != FALSE;
		}

		std::wstring backup;
		if (!CreateTempSiblingPath(target.substr(0, target.find_last_of(L"\\/") + 1), backup))
		{
			return false;
		}
		if (!::ReplaceFileW(target.c_str(), tempPath.c_str(), backup.c_str(), 0, nullptr, nullptr))
		{
			// ReplaceFile can move the original before encountering an error.
			// Restore it without ever overwriting an intervening file.
			if (ReadFileVersion(backup) == expected)
			{
				::MoveFileExW(backup.c_str(), target.c_str(), MOVEFILE_WRITE_THROUGH);
			}
			else if (const auto version = ReadFileVersion(backup); version && !version->sizeHigh && !version->sizeLow)
			{
				::DeleteFileW(backup.c_str());
			}
			return false;
		}
		HANDLE previous = ::CreateFileW(backup.c_str(), DELETE | FILE_READ_ATTRIBUTES,
			FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
		if (previous != INVALID_HANDLE_VALUE)
		{
			retiredImage.Attach(previous);
			if (ReadFileVersion(backup) != expected)
			{
				retiredImage.Close();
			}
		}
		return true;
	}

	inline bool LoadTextFromFile(const std::string& path, std::string& text, std::string& password)
	{
		password.clear();
		return HasExtension(path, ".txt") && ReadWholeFile(utf8_to_wstring(path), text) &&
			wstring_to_utf8(utf8_to_wstring(text)) == text;
	}

	inline bool SaveTextToFile(const std::string& path, const std::string& text, std::string& password, HWND hWnd = 0, LPLOCKNOTEWINTRAITS wintraits = nullptr,
		bool useDarkTheme = false, std::optional<FileVersion>* runningVersion = nullptr, bool allowOverwrite = false)
	{
		if (!runningVersion && HasExtension(path, ".txt"))
		{
			const std::wstring widePath = utf8_to_wstring(path);
			if (widePath.empty())
			{
				return false;
			}

			std::wstring targetFullPath;
			std::wstring targetDirectory;
			if (!GetFullPathAndDirectory(widePath, targetFullPath, targetDirectory))
			{
				return false;
			}

			std::wstring tempPath;
			if (!CreateTempSiblingPath(targetDirectory, tempPath))
			{
				return false;
			}

			std::string verifyText;
			const bool saved =
				WriteWholeFileWithFlush(tempPath, text) &&
				ReadWholeFile(tempPath, verifyText) &&
				verifyText == text &&
				ReplaceFileWithTemp(tempPath, targetFullPath);
			if (!saved)
			{
				::DeleteFileW(tempPath.c_str());
				return false;
			}
			return true;
		}

		if (!runningVersion && !HasExtension(path, ".exe"))
		{
			return false;
		}

		std::string data;
		if (!text.empty())
		{
			if (password.empty())
			{
				password = GetNewPasswordDlg(hWnd, useDarkTheme);
				if (password.empty())
				{
					return false;
				}
			}
			const auto mode = wintraits ? LockNote::Core::ParseKdfModeValue(wintraits->m_nKdfMode)
				: LockNote::Core::KdfMode::Scrypt;
			auto encrypted = LockNote::Core::CryptoService::EncryptToHex(text, password, mode);
			if (!encrypted.succeeded)
			{
				return false;
			}
			data = std::move(encrypted.value);
		}
		else if (Utils::MessageBox(hWnd, WSTR(IDS_TEXT_IS_ENCRYPTED), MB_OKCANCEL | MB_DEFBUTTON2 | MB_ICONWARNING) != IDOK)
		{
			return false;
		}

		std::array<wchar_t, MAX_PATH> modulePath{};
		const DWORD modulePathLength = ::GetModuleFileNameW(Utils::GetModuleHandle(), modulePath.data(), static_cast<DWORD>(modulePath.size()));
		if (modulePathLength == 0 || modulePathLength >= modulePath.size())
		{
			return false;
		}

		const std::wstring targetPath = utf8_to_wstring(path);
		if (targetPath.empty())
		{
			return false;
		}

		std::wstring targetFullPath;
		std::wstring targetDirectory;
		if (!GetFullPathAndDirectory(targetPath, targetFullPath, targetDirectory))
		{
			return false;
		}

		if (runningVersion && (_wcsicmp(targetFullPath.c_str(), modulePath.data()) != 0 ||
			!*runningVersion || ReadFileVersion(targetFullPath) != *runningVersion))
		{
			return false;
		}

		std::wstring tempTargetPath;
		if (!CreateTempSiblingPath(targetDirectory, tempTargetPath))
		{
			return false;
		}

		if (!::CopyFileW(modulePath.data(), tempTargetPath.c_str(), FALSE))
		{
			::DeleteFileW(tempTargetPath.c_str());
			return false;
		}

		const bool verified = WriteNoteResources(tempTargetPath, data, wintraits) &&
			VerifyExecutablePayloadRoundtrip(tempTargetPath, data, password, text);
		const bool saved = verified && (runningVersion
			? ReplaceRunningDocument(tempTargetPath, targetFullPath, *runningVersion)
			: allowOverwrite ? ReplaceFileWithTemp(tempTargetPath, targetFullPath)
			                 : ::MoveFileExW(tempTargetPath.c_str(), targetFullPath.c_str(), MOVEFILE_WRITE_THROUGH) != FALSE);
		if (!saved)
		{
			::DeleteFileW(tempTargetPath.c_str());
			return false;
		}
		if (runningVersion)
		{
			*runningVersion = ReadFileVersion(targetFullPath);
		}

		return true;
	}
}

using namespace Utils;
