// LockNote 2 — encrypted recovery contract. GPL-2.0-or-later.
#pragma once

#include "../RecoveryDraft.h"

inline void TestRecoveryDraft(int& failures)
{
	using LockNote::RecoveryDraft;
	using State = RecoveryDraft::State;
	using Files = LockNote::Core::FileDocumentService;
	using Mode = LockNote::Core::KdfMode;
	constexpr auto mode = Mode::Pbkdf2Sha256;
	constexpr auto password = "local test password";
	constexpr auto text = "Несохранённая заметка\r\nNext line";

	const auto dir = MakeTempDirectory();
	Expect(!dir.empty(), "Recovery creates an isolated fixture", failures);
	if (dir.empty())
		return;
	const auto source = dir + L"\\note.ln2";
	const auto sidecar = source + L".recovery.ln2";
	const auto original = Files::SaveModernDocument(source, "saved", password, mode);
	const auto version = Utils::ReadFileVersion(source);
	Expect(original.succeeded && version, "Recovery starts with a saved document", failures);
	if (original.succeeded && version)
	{
		RecoveryDraft writer, competing, reader;
		std::string restored;
		Expect(!writer.Save(text, password, mode) &&
			writer.Inspect(source, *version, "saved", {}, restored) == State::Absent &&
			!writer.Save(text, {}, mode) && ::GetFileAttributesW(sidecar.c_str()) == INVALID_FILE_ATTRIBUTES,
			"Recovery needs a source and never writes without a password", failures);
		Expect(competing.Inspect(source, *version, "saved", password, restored) == State::Absent &&
			writer.Save(text, password, mode) && !competing.Save("other", password, mode) && !competing.Discard(),
			"First recovery save cannot overwrite a draft created by another editor", failures);
		const auto first = Files::ReadAllText(sidecar);
		const auto parsed = LockNote::Core::ModernDocumentService::TryParseDocument(first.documentText);
		Expect(first.succeeded && parsed && parsed->kdfMode == mode && first.documentText.find(text) == std::string::npos &&
			Files::ReadAllText(source).documentText == original.documentText,
			"Recovery writes only encrypted LN2 with the chosen KDF and leaves the original intact", failures);
		Expect(reader.Inspect(source, *version, "saved", "wrong", restored) == State::Conflict &&
			restored.empty() && !reader.Save(text, password, mode) && !reader.Discard(),
			"Wrong password grants no recovery access", failures);
		{
			RecoveryDraft canceled;
			Expect(canceled.Inspect(source, *version, "saved", password, restored) == State::Restorable && restored == text,
				"Recovery returns the complete UTF-8 draft", failures);
		}
		Expect(reader.Inspect(source, *version, "saved", password, restored) == State::Restorable &&
			restored == text && Files::ReadAllText(sidecar).documentText == first.documentText,
			"Cancel leaves the encrypted draft available after restart", failures);
		const HANDLE locked = ::CreateFileW(sidecar.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
			OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
		Expect(locked != INVALID_HANDLE_VALUE && !writer.Save("blocked", password, mode) && !writer.Discard() &&
			Files::ReadAllText(sidecar).documentText == first.documentText,
			"A failed write or discard preserves the previous encrypted bytes", failures);
		if (locked != INVALID_HANDLE_VALUE)
			::CloseHandle(locked);
		Expect(writer.Save("", password, mode) && !reader.Discard() && !reader.Save(text, password, mode) &&
			reader.Inspect(source, *version, "saved", password, restored) == State::Restorable && restored.empty(),
			"Another editor cannot delete or replace a newer draft, including an empty edit", failures);
		Expect(writer.Save("saved", password, mode) &&
			reader.Inspect(source, *version, "saved", password, restored) == State::Same &&
			reader.Discard() && ::GetFileAttributesW(sidecar.c_str()) == INVALID_FILE_ATTRIBUTES,
			"Only explicit discard removes a verified matching draft", failures);

		Expect(Files::SaveModernDocument(sidecar, "ordinary note", password, mode).succeeded &&
			reader.Inspect(source, *version, "saved", password, restored) == State::Conflict &&
			!reader.Discard() && !reader.Save(text, password, mode) &&
			Files::OpenModernDocument(sidecar, password).document.plaintext == "ordinary note",
			"An unrelated LN2 file with the same password is preserved", failures);
		::DeleteFileW(sidecar.c_str());
		Expect(writer.Inspect(source, *version, "saved", password, restored) == State::Absent &&
			writer.Save(text, password, mode), "Recovery prepares a draft before an external save", failures);
		const auto before = Files::ReadAllText(sidecar).documentText;
		const auto changed = Files::SaveModernDocument(source, "changed", password, mode);
		const auto next = Utils::ReadFileVersion(source);
		Expect(changed.succeeded && next && next != version && !writer.Save("stale", password, mode) &&
			reader.Inspect(source, *version, "saved", password, restored) == State::Conflict &&
			reader.Inspect(source, *next, "changed", password, restored) == State::Conflict &&
			!reader.Discard() && Files::ReadAllText(sidecar).documentText == before,
			"A replaced source cannot import or overwrite an earlier draft", failures);
		Expect(writer.Discard(), "The original editor can retire its own draft after saving", failures);
	}
	::DeleteFileW(sidecar.c_str());
	::DeleteFileW(source.c_str());

	const auto exe = dir + L"\\portable.exe";
	const auto draftPath = exe + L".recovery.ln2";
	const auto moved = dir + L"\\moved.ln2";
	const auto fixture = dir + L"\\fixture.txt";
	const bool created = Files::ExportPlainText(fixture, "test image").succeeded &&
		::MoveFileExW(fixture.c_str(), exe.c_str(), MOVEFILE_WRITE_THROUGH);
	const auto image = Utils::ReadFileVersion(exe);
	RecoveryDraft portable;
	std::string result;
	Expect(created && image && portable.Inspect(exe, *image, {}, password, result) == State::Absent &&
		portable.Save(text, password, Mode::Scrypt) &&
		portable.Inspect(exe, *image, {}, password, result) == State::Restorable && result == text,
		"Portable EXE recovery uses a separate encrypted draft", failures);
	if (image && ::CreateHardLinkW(moved.c_str(), draftPath.c_str(), nullptr))
	{
		RecoveryDraft other;
		Expect(!portable.Save("replacement", password, mode) && !portable.Discard() &&
			other.Inspect(exe, *image, {}, password, result) == State::Conflict,
			"Recovery refuses multiple hard links to the same draft", failures);
		::DeleteFileW(moved.c_str());
	}
	else
		std::cout << "[SKIP] Recovery hard link fixture unavailable\n";
	if (image && ::MoveFileExW(draftPath.c_str(), moved.c_str(), MOVEFILE_WRITE_THROUGH) &&
		::CreateSymbolicLinkW(draftPath.c_str(), moved.c_str(), SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE))
	{
		Expect(!portable.Save("replacement", password, mode) && !portable.Discard() &&
			portable.Inspect(exe, *image, {}, password, result) == State::Conflict &&
			(::GetFileAttributesW(draftPath.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT) != 0,
			"Recovery refuses symbolic links even when they point to the original draft", failures);
	}
	else
		std::cout << "[SKIP] Recovery symlink fixture unavailable\n";
	::DeleteFileW(fixture.c_str());
	::DeleteFileW(draftPath.c_str());
	::DeleteFileW(moved.c_str());
	::DeleteFileW(exe.c_str());
	Expect(::RemoveDirectoryW(dir.c_str()) != FALSE, "Recovery leaves no temporary files", failures);
}
