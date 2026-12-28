// LockNote 2 — offline migration of closed, encrypted LockNote executables. GPL-2.0-or-later.
#pragma once

#include <atlfile.h>
#include <winver.h>
#include "utils.h"
#include "resource.h"

#pragma comment(lib, "version.lib")

namespace LockNote::Upgrade
{
	enum class Result
	{
		Success, WrongPassword, InvalidNote, AlreadyCurrent, Busy, RecoveryPending,
		BackupExists, BackupKept, Failed, CheckFiles
	};

	inline Result CheckNeighbors(const std::wstring& target)
	{
		for (const auto& [suffix, conflict] : { std::pair{ L".recovery.ln2", Result::RecoveryPending },
			std::pair{ L".bak", Result::BackupExists } })
		{
			if (::GetFileAttributesW((target + suffix).c_str()) != INVALID_FILE_ATTRIBUTES)
				return conflict;
			if (::GetLastError() != ERROR_FILE_NOT_FOUND)
				return Result::Failed;
		}
		return Result::Success;
	}

	// Version metadata filters incompatible files. It does not authenticate executable code.
	inline ULONGLONG Version(const std::wstring& path)
	{
		DWORD ignored{};
		const DWORD size = ::GetFileVersionInfoSizeW(path.c_str(), &ignored);
		if (!size || size > MAXWORD) return 0;
		std::vector<BYTE> bytes(size);
		void* value{};
		UINT count{};
		if (!::GetFileVersionInfoW(path.c_str(), 0, size, bytes.data()) ||
			!::VerQueryValueW(bytes.data(), L"\\StringFileInfo\\000004b0\\ProductName", &value, &count) ||
			!count || std::wstring_view(static_cast<LPCWSTR>(value), count - 1) != L"LockNote 2 (ansidium)" ||
			!::VerQueryValueW(bytes.data(), L"\\", &value, &count) || count < sizeof(VS_FIXEDFILEINFO))
			return 0;
		const auto& info = *static_cast<const VS_FIXEDFILEINFO*>(value);
		if (info.dwSignature != VS_FFI_SIGNATURE || info.dwFileType != VFT_APP) return 0;
		return (static_cast<ULONGLONG>(info.dwFileVersionMS) << 32) | info.dwFileVersionLS;
	}

	// Never execute the selected file. Views remain valid only while this mapping is alive.
	struct Resources
	{
		explicit Resources(const std::wstring& path) : module(::LoadLibraryExW(path.c_str(), nullptr,
			LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE | LOAD_LIBRARY_AS_IMAGE_RESOURCE)) {}
		Resources(const Resources&) = delete;
		Resources& operator=(const Resources&) = delete;
		~Resources() { if (module) ::FreeLibrary(module); }

		std::optional<std::string_view> Read(LPCWSTR type, LPCWSTR name, size_t limit) const
		{
			if (!module) return {};
			const auto info = ::FindResourceW(module, name, type);
			if (!info)
			{
				const auto error = ::GetLastError();
				if (error == ERROR_RESOURCE_TYPE_NOT_FOUND || error == ERROR_RESOURCE_NAME_NOT_FOUND)
					return std::string_view{};
				return {};
			}
			const DWORD size = ::SizeofResource(module, info);
			if (!size || size - 1 > limit ||
				!::EnumResourceLanguagesW(module, type, name, NeutralOnly, 0)) return {};
			const auto resource = ::LoadResource(module, info);
			if (!resource) return {};
			const auto data = static_cast<const char*>(::LockResource(resource));
			if (!data || data[size - 1] || std::memchr(data, 0, size - 1)) return {};
			return std::string_view(data, size - 1);
		}

		std::optional<std::string_view> Payload() const
		{
			return Read(L"PAYLOAD", L"CONTENT", Core::CryptoService::MaxSupportedEncryptedHexChars());
		}

		LOCKNOTEWINTRAITS Settings() const
		{
			auto number = [this](LPCWSTR name, int minValue, int maxValue, int fallback)
			{
				int n{};
				const auto v = Read(L"INFORMATION", name, 12);
				return v && Utils::TryParseInt(std::string(*v), n) && n >= minValue && n <= maxValue ? n : fallback;
			};
			LOCKNOTEWINTRAITS settings;
			settings.m_nWindowSizeX = number(L"SIZEX", 0, MAXWORD, 0);
			settings.m_nWindowSizeY = number(L"SIZEY", 0, MAXWORD, 0);
			settings.m_nFontSize = number(L"FONTSIZE", 9, 48, 12);
			settings.m_wrap = number(L"WORDWRAP", 0, 1, 1) != 0;
			settings.m_toolbar = number(L"FORMATBAR", 0, 1, 1) != 0;
			settings.m_nLangId = number(L"LANGID", 0, MAXWORD, 0);
			settings.m_nKdfMode = number(L"KDFMODE", 1, 2, static_cast<int>(Core::KdfMode::Scrypt));
			settings.m_nThemeMode = number(L"THEMEMODE", 0, 2, 0);
			const auto font = Read(L"INFORMATION", L"TYPEFACE", LF_FACESIZE - 1);
			for (const char* face : { NAME_FONT_CONSOLAS, NAME_FONT_ARIAL, NAME_FONT_COURIER_NEW,
				NAME_FONT_LUCIDA_CONSOLE, NAME_FONT_TAHOMA, NAME_FONT_VERDANA, NAME_FONT_CASCADIA_CODE })
				if (font && *font == face) settings.m_strFontName = face;
			return settings;
		}

	private:
		static BOOL CALLBACK NeutralOnly(HMODULE, LPCWSTR, LPCWSTR, WORD language, LONG_PTR)
		{
			return language == LANG_NEUTRAL;
		}
		HMODULE module;
	};

	inline Result Authenticate(std::string_view payload, std::string_view password)
	{
		if (payload.empty() || payload.size() % 2) return Result::InvalidNote;
		auto decoded = Core::CryptoService::DecryptFromHex(payload, password);
		if (!decoded.succeeded)
			return decoded.errorCode == "decrypt-failed" ? Result::WrongPassword : Result::InvalidNote;
		const auto& text = decoded.value;
		const bool valid = !text.empty() && text.size() <= Core::CryptoService::MaxSupportedPlaintextBytes() &&
			text.find('\0') == std::string::npos &&
			::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0) > 0;
		SecureZeroMemory(decoded.value.data(), decoded.value.size());
		return valid ? Result::Success : Result::InvalidNote;
	}

	// Hold the measured file, not just its name. Write access also excludes mapped images.
	inline bool OpenChecked(ATL::CHandle& file, const std::wstring& path,
		const std::optional<Utils::FileVersion>& expected, DWORD access = GENERIC_READ)
	{
		if (!expected) return false;
		// A short-lived reader can prevent exclusive access to a closed note.
		// Retry only the open on the upgrade worker, never the replacement.
		for (DWORD delay : { 0u, 20u, 40u, 80u, 160u })
		{
			if (delay) ::Sleep(delay);
			const HANDLE h = ::CreateFileW(path.c_str(), access, access == GENERIC_READ ? FILE_SHARE_READ : 0,
				nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
			if (h != INVALID_HANDLE_VALUE)
			{
				file.Attach(h);
				return Utils::ReadHandleVersion(file, true) == expected;
			}
			if (::GetLastError() != ERROR_SHARING_VIOLATION) break;
		}
		return false;
	}

	inline bool Rename(HANDLE file, const std::wstring& path)
	{
		// Supply a full path and never replace a file that arrived between checks.
		struct { FILE_RENAME_INFO info; WCHAR extra[MAX_PATH]; } request{};
		if (path.size() >= MAX_PATH) return false;
		request.info.FileNameLength = static_cast<DWORD>(path.size() * sizeof(WCHAR));
		std::memcpy(request.info.FileName, path.data(), request.info.FileNameLength);
		return ::SetFileInformationByHandle(file, FileRenameInfo, &request.info, sizeof(request)) != FALSE;
	}

	inline bool CopyPermissions(HANDLE source, HANDLE destination)
	{
		DWORD size{};
		::GetKernelObjectSecurity(source, DACL_SECURITY_INFORMATION, nullptr, 0, &size);
		if (!size) return false;
		std::vector<BYTE> acl(size);
		return ::GetKernelObjectSecurity(source, DACL_SECURITY_INFORMATION, acl.data(), size, &size) &&
			::SetKernelObjectSecurity(destination, DACL_SECURITY_INFORMATION, acl.data());
	}

	struct StagingFile
	{
		std::wstring path;
		std::optional<Utils::FileVersion> version;

		bool Create(const std::wstring& source, const std::wstring& directory)
		{
			GUID id{};
			wchar_t name[40]{};
			if (FAILED(::CoCreateGuid(&id)) || !::StringFromGUID2(id, name, _countof(name))) return false;
			path = directory + name + L".tmp";
			if (!::CopyFileW(source.c_str(), path.c_str(), TRUE)) return false;
			version = Utils::ReadFileVersion(path, true);
			return version.has_value();
		}

		~StagingFile()
		{
			ATL::CHandle file;
			if (OpenChecked(file, path, version, DELETE))
			{
				FILE_DISPOSITION_INFO remove{ TRUE };
				::SetFileInformationByHandle(file, FileDispositionInfo, &remove, sizeof(remove));
			}
		}
	};

	inline Result Apply(const std::wstring& targetPath, std::string_view password,
		const std::optional<Utils::FileVersion>& expected,
		const std::optional<Utils::FileVersion>& templateVersion, bool keepBackup)
	{
		std::wstring target, directory;
		if (!expected || expected == templateVersion || password.empty() ||
			!Utils::GetFullPathAndDirectory(targetPath, target, directory) ||
			target.size() + std::wstring_view(L".recovery.ln2").size() >= MAX_PATH ||
			target.find(L':', 2) != std::wstring::npos || !Utils::HasExtension(wstring_to_utf8(target), ".exe") ||
			(::GetFileAttributesW(target.c_str()) & (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_ENCRYPTED)))
			return Result::InvalidNote;

		// A running 2.x editor can already have replaced its on-disk image after Ctrl+S.
		CAtlFileMapping<HWND> reservation;
		BOOL existed{};
		if (FAILED(reservation.MapSharedMem(sizeof(HWND), Utils::InstanceName(target).c_str(), &existed)) || existed)
			return Result::Busy;
		if (const auto conflict = CheckNeighbors(target); conflict != Result::Success) return conflict;

		std::array<wchar_t, MAX_PATH> path{};
		const DWORD length = ::GetModuleFileNameW(nullptr, path.data(), MAX_PATH);
		if (!length || length >= MAX_PATH || Utils::retiredImage.m_h) return Result::Failed;
		const std::wstring source(path.data(), length);
		ATL::CHandle editor, original;
		if (!OpenChecked(editor, source, templateVersion) || Resources(source).Payload() != std::string_view{})
			return Result::Failed;
		if (!OpenChecked(original, target, expected)) return Result::Busy;
		const auto current = Version(source);
		const auto previous = Version(target);
		constexpr ULONGLONG firstSupported = 0x0002000200000000ULL; // 2.2.0.0
		if (!current || previous < firstSupported) return Result::InvalidNote;
		if (previous >= current) return Result::AlreadyCurrent;

		std::string payload;
		LOCKNOTEWINTRAITS settings;
		{
			const Resources note(target);
			const auto data = note.Payload();
			if (!data) return Result::InvalidNote;
			const auto authenticated = Authenticate(*data, password);
			if (authenticated != Result::Success) return authenticated;
			payload.assign(*data);
			settings = note.Settings();
		}

		StagingFile stage;
		if (!stage.Create(source, directory) || !Utils::WriteNoteResources(stage.path, payload, &settings))
			return Result::Failed;
		// EndUpdateResource can replace the temporary image. Adopt it only after verification.
		const auto written = Utils::ReadFileVersion(stage.path, true);
		if (!written || Version(stage.path) != current || Resources(stage.path).Payload() != payload)
			return Result::Failed;
		stage.version = written;

		const auto backup = target + L".bak";
		ATL::CHandle candidate;
		constexpr DWORD exclusive = GENERIC_READ | GENERIC_WRITE | DELETE;
		if (!OpenChecked(candidate, stage.path, stage.version, exclusive | WRITE_DAC)) return Result::Failed;
		original.Close();
		if (!OpenChecked(original, target, expected, exclusive)) return Result::Busy;
		// Read permissions from the revalidated handle after any wait for readers.
		if (!CopyPermissions(original, candidate) || !::FlushFileBuffers(candidate)) return Result::Failed;
		if (const auto conflict = CheckNeighbors(target); conflict != Result::Success) return conflict;

		// Do not allocate between renames. A crash in this interval leaves the original at .exe.bak.
		if (!Rename(original, backup)) return Result::Failed;
		if (!Rename(candidate, target))
			return Rename(original, target) ? Result::Failed : Result::CheckFiles;
		const auto published = stage.version;
		stage.version.reset();
		candidate.Close();

		// Only retire the held original after re-reading the published, authenticated ciphertext.
		// Any failure past this point leaves the exact original intact at the backup path.
		try
		{
			ATL::CHandle verified;
			if (!OpenChecked(verified, target, published) || Version(target) != current ||
				Resources(target).Payload() != payload || Utils::ReadHandleVersion(original, true) != expected)
				return Result::CheckFiles;
			if (keepBackup) return Result::Success;
			FILE_DISPOSITION_INFO remove{ TRUE };
			return ::SetFileInformationByHandle(original, FileDispositionInfo, &remove, sizeof(remove))
				? Result::Success : Result::BackupKept;
		}
		catch (...)
		{
			return Result::CheckFiles;
		}
	}
}
