// LockNote 2 — encrypted crash recovery. GPL-2.0-or-later.
#pragma once

#include "FileVersion.h"
#include "src/LockNote.Core/LockNoteCore.h"

#include <array>
#include <utility>

namespace LockNote
{
	// Serialize operations per editor. Closing or abandoning an editor never removes a draft.
	class RecoveryDraft
	{
	public:
		enum class State { Absent, Same, Restorable, Conflict };

		State Inspect(const std::wstring& originalPath, const Utils::FileVersion& originalVersion,
			std::string_view savedText, std::string_view password, std::string& restoredText)
		{
			*this = {};
			SecureZeroMemory(restoredText.data(), restoredText.size());
			restoredText.clear();
			if (Utils::ReadFileVersion(originalPath) != originalVersion)
				return State::Conflict;

			const auto path = originalPath + L".recovery.ln2";
			if (Missing(path))
			{
				m_original = originalPath;
				m_version = originalVersion;
				return State::Absent;
			}

			const auto version = Utils::ReadFileVersion(path, true);
			if (!version || password.empty())
				return State::Conflict;
			auto opened = Core::FileDocumentService::OpenModernDocument(path, password);
			[[maybe_unused]] const Wipe wipe{ opened.document.plaintext };
			const std::string_view payload = opened.document.plaintext;
			const auto prefix = Prefix(originalVersion);
			if (!opened.succeeded || !payload.starts_with(prefix) ||
				Utils::ReadFileVersion(path, true) != version || Utils::ReadFileVersion(originalPath) != originalVersion)
				return State::Conflict;

			const auto text = payload.substr(prefix.size());
			if (!ValidText(text))
				return State::Conflict;
			m_original = originalPath;
			m_version = originalVersion;
			m_draftVersion = version;
			m_snapshot = std::move(opened.documentText);
			if (text == savedText)
				return State::Same;
			restoredText.assign(text);
			return State::Restorable;
		}

		bool Save(std::string_view text, std::string_view password, Core::KdfMode mode)
		{
			if (m_original.empty() || password.empty() || Utils::ReadFileVersion(m_original) != m_version)
				return false;
			const auto path = m_original + L".recovery.ln2";
			auto payload = Prefix(m_version);
			if (text.size() > Core::CryptoService::MaxSupportedPlaintextBytes() - payload.size() ||
				!ValidText(text) || (m_draftVersion && Utils::ReadFileVersion(path, true) != m_draftVersion))
				return false;
			[[maybe_unused]] const Wipe wipe{ payload };
			payload.append(text);
			// Even an empty snapshot is an explicit precondition: create only if absent.
			auto saved = Core::FileDocumentService::SaveModernDocument(path, payload, password, mode, m_snapshot);
			if (!saved.succeeded)
				return false;
			m_snapshot = std::move(saved.documentText);
			m_draftVersion = Utils::ReadFileVersion(path, true);
			if (!m_draftVersion)
				m_original.clear();
			return m_draftVersion.has_value();
		}

		bool Discard()
		{
			if (m_original.empty())
				return false;
			const auto path = m_original + L".recovery.ln2";
			if (!m_draftVersion)
				return Missing(path);
			const HANDLE file = ::CreateFileW(path.c_str(), GENERIC_READ | DELETE, FILE_SHARE_READ,
				nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
			if (file == INVALID_HANDLE_VALUE)
				return false;
			// Check and delete through the same handle. The original may already have been saved.
			FILE_DISPOSITION_INFO disposition{ TRUE };
			const bool removed = Utils::ReadHandleVersion(file, true) == m_draftVersion &&
				MatchesSnapshot(file) && ::SetFileInformationByHandle(file, FileDispositionInfo, &disposition, sizeof(disposition));
			if (!::CloseHandle(file) || !removed)
				return false;
			m_draftVersion.reset();
			m_snapshot.clear();
			return true;
		}

	private:
		struct Wipe
		{
			std::string& value;
			~Wipe() { SecureZeroMemory(value.data(), value.size()); }
		};

		static bool Missing(const std::wstring& path)
		{
			return ::GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES && ::GetLastError() == ERROR_FILE_NOT_FOUND;
		}

		static bool ValidText(std::string_view text)
		{
			return text.empty() || (text.find('\0') == std::string_view::npos &&
				::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0) > 0);
		}

		static std::string Prefix(const Utils::FileVersion& v)
		{
			// All binding metadata is inside the authenticated LN2 payload.
			std::string prefix = "LockNote Recovery v1";
			for (const DWORD field : { v.volume, v.indexHigh, v.indexLow, v.sizeHigh, v.sizeLow, v.timeHigh, v.timeLow })
				prefix += " " + std::to_string(field);
			return prefix + "\n";
		}

		bool MatchesSnapshot(HANDLE file) const
		{
			std::array<char, 8192> buffer;
			std::string_view remaining = m_snapshot;
			while (!remaining.empty())
			{
				DWORD count = 0;
				if (!::ReadFile(file, buffer.data(), static_cast<DWORD>(buffer.size()), &count, nullptr) ||
					!count || !remaining.starts_with(std::string_view(buffer.data(), count)))
					return false;
				remaining.remove_prefix(count);
			}
			return true;
		}

		std::wstring m_original;
		Utils::FileVersion m_version{};
		std::optional<Utils::FileVersion> m_draftVersion;
		std::string m_snapshot;
	};
}
