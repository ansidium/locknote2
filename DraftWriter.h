// LockNote 2 — one encrypted checkpoint at a time. GPL-2.0-or-later.
#pragma once

#include <atomic>
#include <thread>
#include "RecoveryDraft.h"

namespace LockNote
{
	class DraftWriter
	{
		RecoveryDraft draft;
		std::thread worker;
		std::atomic<bool> running{};
		bool succeeded{ true };
		// Keep using the credentials of the last committed version. A pending
		// password change must not make a draft unreadable after a crash.
		CryptoPP::SecBlock<char> key;
		Core::KdfMode profile{};

	public:
		~DraftWriter() { finish(); }

		RecoveryDraft::State open(const std::wstring& path, const std::optional<Utils::FileVersion>& version,
			const std::string& saved, const std::string& password, Core::KdfMode mode, std::string& restored)
		{
			finish();
			key.CleanNew(0);
			if (password.empty()) return RecoveryDraft::State::Absent;
			if (!version) return RecoveryDraft::State::Conflict;
			const auto state = draft.Inspect(path, *version, saved, password, restored);
			if (state != RecoveryDraft::State::Conflict)
			{
				key.Assign(password.data(), password.size());
				profile = mode;
			}
			return state;
		}

		void disable() { finish(); key.CleanNew(0); }
		bool enabled() const { return key.size() != 0; }
		bool busy() const { return running.load(); }

		bool finish()
		{
			if (!worker.joinable()) return true;
			worker.join();
			return succeeded;
		}

		bool discard()
		{
			finish();
			return !enabled() || draft.Discard();
		}

		bool start(const std::string& text)
		{
			if (!enabled() || worker.joinable()) return false;
			try
			{
				running = true;
				worker = std::thread([this, copy = CryptoPP::SecBlock<char>(text.data(), text.size())] {
					try
					{
						succeeded = draft.Save({copy.data(), copy.size()}, {key.data(), key.size()}, profile);
					}
					catch (...) { succeeded = false; }
					running = false;
				});
				return true;
			}
			catch (...)
			{
				running = false;
				return false;
			}
		}
	};
}
