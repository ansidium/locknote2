#include "../src/LockNote.Core/LockNoteCore.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <iostream>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace
{
	void Expect(const bool condition, const char* testName, int& failures)
	{
		if (condition)
		{
			std::cout << "[PASS] " << testName << '\n';
			return;
		}

		std::cout << "[FAIL] " << testName << '\n';
		++failures;
	}

	bool RoundTripHex(const LockNote::Core::KdfMode mode)
	{
		const std::string plaintext = "LockNote2 core smoke payload: Cyrillic placeholder text";
		const std::string password = "dummy test password";
		const LockNote::Core::CryptoResult encrypted =
			LockNote::Core::CryptoService::EncryptToHex(plaintext, password, mode);
		if (!encrypted.succeeded)
		{
			return false;
		}

		const LockNote::Core::CryptoResult decrypted =
			LockNote::Core::CryptoService::DecryptFromHex(encrypted.value, password);
		return decrypted.succeeded && decrypted.value == plaintext;
	}

	bool WrongPasswordIsRejected()
	{
		const LockNote::Core::CryptoResult encrypted =
			LockNote::Core::CryptoService::EncryptToHex("secret", "right-password", LockNote::Core::KdfMode::Scrypt);
		if (!encrypted.succeeded)
		{
			return false;
		}

		const LockNote::Core::CryptoResult decrypted =
			LockNote::Core::CryptoService::DecryptFromHex(encrypted.value, "wrong-password");
		return !decrypted.succeeded && decrypted.errorCode == "decrypt-failed";
	}

	bool TamperIsRejected()
	{
		LockNote::Core::CryptoResult encrypted =
			LockNote::Core::CryptoService::EncryptToHex("secret", "password", LockNote::Core::KdfMode::Scrypt);
		if (!encrypted.succeeded || encrypted.value.size() < 8)
		{
			return false;
		}

		encrypted.value[encrypted.value.size() / 2] = encrypted.value[encrypted.value.size() / 2] == 'A' ? 'B' : 'A';
		const LockNote::Core::CryptoResult decrypted =
			LockNote::Core::CryptoService::DecryptFromHex(encrypted.value, "password");
		return !decrypted.succeeded;
	}

	bool ModernDocumentRoundTrip()
	{
		const std::string plaintext = "Modern ln2 document payload";
		const std::string password = "document password";
		const LockNote::Core::CryptoResult document =
			LockNote::Core::ModernDocumentService::EncryptToDocument(
				plaintext,
				password,
				LockNote::Core::KdfMode::Pbkdf2Sha256);
		if (!document.succeeded)
		{
			return false;
		}

		const std::optional<LockNote::Core::ModernDocument> parsed =
			LockNote::Core::ModernDocumentService::TryParseDocument(document.value);
		if (!parsed || parsed->kdfMode != LockNote::Core::KdfMode::Pbkdf2Sha256)
		{
			return false;
		}

		const LockNote::Core::DocumentResult decrypted =
			LockNote::Core::ModernDocumentService::DecryptDocument(document.value, password);
		return decrypted.succeeded &&
			decrypted.plaintext == plaintext &&
			decrypted.kdfMode == LockNote::Core::KdfMode::Pbkdf2Sha256;
	}

	bool ForgedKdfMetadataIsRejected()
	{
		LockNote::Core::CryptoResult document =
			LockNote::Core::ModernDocumentService::EncryptToDocument(
				"metadata mismatch payload",
				"document password",
				LockNote::Core::KdfMode::Scrypt);
		if (!document.succeeded)
		{
			return false;
		}

		const std::string from = "KdfMode: scrypt";
		const std::string to = "KdfMode: pbkdf2-sha256";
		const size_t pos = document.value.find(from);
		if (pos == std::string::npos)
		{
			return false;
		}
		document.value.replace(pos, from.size(), to);

		const LockNote::Core::DocumentResult decrypted =
			LockNote::Core::ModernDocumentService::DecryptDocument(document.value, "document password");
		return !decrypted.succeeded && decrypted.errorCode == "kdf-metadata-mismatch";
	}

	bool DuplicateDocumentHeadersAreRejected()
	{
		const std::string document =
			"LockNote2 Document v1\n"
			"KdfMode: scrypt\n"
			"KdfMode: scrypt\n"
			"Payload-Hex: AABB\n";
		return !LockNote::Core::ModernDocumentService::TryParseDocument(document).has_value();
	}

	bool CrLfDocumentRoundTrip()
	{
		LockNote::Core::CryptoResult document =
			LockNote::Core::ModernDocumentService::EncryptToDocument(
				"crlf payload",
				"document password",
				LockNote::Core::KdfMode::Pbkdf2Sha256);
		if (!document.succeeded)
		{
			return false;
		}

		std::string crlf;
		for (const char ch : document.value)
		{
			if (ch == '\n')
			{
				crlf += "\r\n";
			}
			else
			{
				crlf += ch;
			}
		}

		const LockNote::Core::DocumentResult decrypted =
			LockNote::Core::ModernDocumentService::DecryptDocument(crlf, "document password");
		return decrypted.succeeded && decrypted.plaintext == "crlf payload";
	}

	std::wstring MakeTempDirectory()
	{
		std::wstring directory(MAX_PATH, L'\0');
		const DWORD length = ::GetTempPathW(static_cast<DWORD>(directory.size()), directory.data());
		if (length == 0 || length >= directory.size())
		{
			return {};
		}
		directory.resize(length);

		std::wstring name = L"ln2-core-";
		name += std::to_wstring(::GetCurrentProcessId());
		name += L"-";
		name += std::to_wstring(::GetTickCount());
		name += L"-";
		name.push_back(static_cast<wchar_t>(0x0442));
		name.push_back(static_cast<wchar_t>(0x0435));
		name.push_back(static_cast<wchar_t>(0x0441));
		name.push_back(static_cast<wchar_t>(0x0442));

		directory += name;
		if (!::CreateDirectoryW(directory.c_str(), nullptr))
		{
			return {};
		}
		return directory;
	}

	void TestPlainTextImport(int& failures)
	{
		using LockNote::Core::FileDocumentService;
		using namespace std::string_view_literals;

		const std::wstring directory = MakeTempDirectory();
		if (directory.empty())
		{
			Expect(false, "create TXT test directory", failures);
			return;
		}
		const auto path = directory + L"\\\u0417\u0430\u043C\u0435\u0442\u043A\u0430.TxT";
		const auto check = [&](const char* name, std::string_view source, std::optional<std::string_view> expected,
			UINT fallback = CP_ACP) {
			const HANDLE file = ::CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
				FILE_ATTRIBUTE_NORMAL, nullptr);
			if (file == INVALID_HANDLE_VALUE)
			{
				Expect(false, name, failures);
				return;
			}
			DWORD written{};
			const bool ready = ::WriteFile(file, source.data(), static_cast<DWORD>(source.size()), &written, nullptr)
				&& written == source.size();
			::CloseHandle(file);
			const auto imported = FileDocumentService::ImportPlainText(path, fallback);
			const auto original = FileDocumentService::ReadAllText(path);
			Expect(ready && original.succeeded && original.documentText == source &&
				imported.succeeded == expected.has_value() &&
				imported.documentText == expected.value_or(""sv), name, failures);
		};

		constexpr auto sample = "\xD0\xAF\xF0\x9F\x98\x80\r\n"sv; // Cyrillic, a surrogate pair and CRLF.
		check("UTF-8 without BOM takes precedence over ANSI", sample, sample, 1251);
		check("UTF-8 BOM stripped once", "\xEF\xBB\xBF\xEF\xBB\xBFx"sv, "\xEF\xBB\xBFx"sv);
		check("UTF-16LE BOM", "\xFF\xFE\x2F\x04\x3D\xD8\x00\xDE\r\0\n\0"sv, sample);
		check("UTF-16BE BOM", "\xFE\xFF\x04\x2F\xD8\x3D\xDE\x00\0\r\0\n"sv, sample);
		check("Windows-1251 fallback", "\xCF\xF0\xE8\xE2\xE5\xF2"sv,
			"\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82"sv, 1251);
		check("empty TXT", ""sv, ""sv);
		check("UTF-16 BOM only", "\xFE\xFF"sv, ""sv);
		check("invalid tagged UTF-8 rejected before ANSI", "\xEF\xBB\xBF\xFF"sv, std::nullopt, 1251);
		check("malformed UTF-8 with UTF-8 ACP", "\xC0\xAF"sv, std::nullopt, CP_UTF8);
		check("unpaired UTF-16 surrogate rejected", "\xFF\xFE\x00\xD8"sv, std::nullopt);
		check("truncated UTF-16 rejected", "\xFE\xFF\x12"sv, std::nullopt);
		check("UTF-32 BOM not mistaken for UTF-16", "\xFF\xFE\x00\x00\x41\0\0\0"sv, std::nullopt);
		check("embedded NUL rejected", "abc\0def"sv, std::nullopt);

		const auto exported = FileDocumentService::ExportPlainText(path, std::string(sample));
		const auto rejected = FileDocumentService::ExportPlainText(path, "\xff");
		const auto original = FileDocumentService::ReadAllText(path);
		Expect(exported.succeeded && !rejected.succeeded && original.succeeded && original.documentText == sample,
			"TXT export preserves UTF-8 bytes and invalid export leaves the file unchanged", failures);
		const auto markdown = directory + L"\\notes.MD";
		const std::string heading = "# " + std::string(sample);
		const auto savedMd = FileDocumentService::ExportPlainText(markdown, heading);
		const auto openedMd = FileDocumentService::ImportPlainText(markdown);
		Expect(savedMd.succeeded && openedMd.succeeded && openedMd.documentText == heading,
			"Markdown imports and exports as ordinary UTF-8 text", failures);
		::DeleteFileW(markdown.c_str());
		Expect(!FileDocumentService::ExportPlainText(directory + L"\\note.ln2", "example").succeeded,
			"plain export cannot overwrite encrypted notes", failures);
		::DeleteFileW(path.c_str());
		::RemoveDirectoryW(directory.c_str());
	}

	std::wstring ToExtendedPath(const std::wstring& path)
	{
		if (path.rfind(LR"(\\?\)", 0) == 0)
		{
			return path;
		}
		return LR"(\\?\)" + path;
	}

	bool ModernDocumentFileRoundTrip()
	{
		const std::wstring directory = MakeTempDirectory();
		if (directory.empty())
		{
			return false;
		}
		const std::wstring path = directory + L"\\note.ln2";
		const std::string plaintext = "file document payload";
		const std::string password = "file password";

		const LockNote::Core::FileResult saved =
			LockNote::Core::FileDocumentService::SaveModernDocument(
				path,
				plaintext,
				password,
				LockNote::Core::KdfMode::Pbkdf2Sha256);
		const LockNote::Core::FileResult opened =
			LockNote::Core::FileDocumentService::OpenModernDocument(path, password);
		const LockNote::Core::FileResult wrongPassword =
			LockNote::Core::FileDocumentService::OpenModernDocument(path, "wrong password");
		const LockNote::Core::FileResult finalRead =
			LockNote::Core::FileDocumentService::ReadAllText(path);

		::DeleteFileW(path.c_str());
		::RemoveDirectoryW(directory.c_str());

		return saved.succeeded &&
			saved.document.succeeded &&
			saved.document.plaintext.empty() &&
			finalRead.succeeded &&
			finalRead.documentText == saved.documentText &&
			opened.succeeded &&
			opened.document.plaintext == plaintext &&
			opened.document.kdfMode == LockNote::Core::KdfMode::Pbkdf2Sha256 &&
			!wrongPassword.succeeded &&
			wrongPassword.errorCode == "decrypt-failed";
	}

	bool SaveRejectsUnsupportedExtension()
	{
		const std::wstring directory = MakeTempDirectory();
		if (directory.empty())
		{
			return false;
		}
		const std::wstring path = directory + L"\\note.txt";
		const LockNote::Core::FileResult saved =
			LockNote::Core::FileDocumentService::SaveModernDocument(
				path,
				"plaintext",
				"password",
				LockNote::Core::KdfMode::Scrypt);
		const DWORD attributes = ::GetFileAttributesW(path.c_str());
		::RemoveDirectoryW(directory.c_str());
		return !saved.succeeded &&
			saved.errorCode == "unsupported-extension" &&
			attributes == INVALID_FILE_ATTRIBUTES;
	}

	bool SaveToMissingDirectoryFails()
	{
		const std::wstring directory = MakeTempDirectory();
		if (directory.empty())
		{
			return false;
		}
		const std::wstring path = directory + L"\\missing\\note.ln2";
		const LockNote::Core::FileResult saved =
			LockNote::Core::FileDocumentService::SaveModernDocument(
				path,
				"plaintext",
				"password",
				LockNote::Core::KdfMode::Scrypt);
		::RemoveDirectoryW(directory.c_str());
		return !saved.succeeded && saved.errorCode == "temp-create-failed";
	}

	bool SaveOverwritesExistingTarget()
	{
		const std::wstring directory = MakeTempDirectory();
		if (directory.empty())
		{
			return false;
		}
		const std::wstring path = directory + L"\\note.ln2";
		const std::string password = "file password";

		const LockNote::Core::FileResult first =
			LockNote::Core::FileDocumentService::SaveModernDocument(
				path,
				"first payload",
				password,
				LockNote::Core::KdfMode::Scrypt);
		const LockNote::Core::FileResult second =
			LockNote::Core::FileDocumentService::SaveModernDocument(
				path,
				"second payload",
				password,
				LockNote::Core::KdfMode::Pbkdf2Sha256, first.documentText);
		const auto stale = LockNote::Core::FileDocumentService::SaveModernDocument(
			path, "stale edit", password, LockNote::Core::KdfMode::Scrypt, first.documentText);
		const LockNote::Core::FileResult opened =
			LockNote::Core::FileDocumentService::OpenModernDocument(path, password);

		::DeleteFileW(path.c_str());
		::RemoveDirectoryW(directory.c_str());

		return first.succeeded &&
			second.succeeded &&
			!stale.succeeded && stale.errorCode == "document-changed" &&
			second.document.plaintext.empty() &&
			opened.succeeded &&
			opened.document.plaintext == "second payload" &&
			opened.document.kdfMode == LockNote::Core::KdfMode::Pbkdf2Sha256;
	}

	bool SaveToDeepExtendedPath()
	{
		const std::wstring directory = MakeTempDirectory();
		if (directory.empty())
		{
			return false;
		}

		std::vector<std::wstring> createdDirectories;
		std::wstring current = ToExtendedPath(directory);
		for (int index = 0; index < 6; ++index)
		{
			current += L"\\segment-";
			current += std::to_wstring(index);
			current += L"-abcdefghijklmnopqrstuvwxyz0123456789";
			if (!::CreateDirectoryW(current.c_str(), nullptr))
			{
				for (auto it = createdDirectories.rbegin(); it != createdDirectories.rend(); ++it)
				{
					::RemoveDirectoryW(it->c_str());
				}
				::RemoveDirectoryW(directory.c_str());
				return false;
			}
			createdDirectories.push_back(current);
		}

		const std::wstring path = current + L"\\deep-note.ln2";
		const LockNote::Core::FileResult saved =
			LockNote::Core::FileDocumentService::SaveModernDocument(
				path,
				"deep path payload",
				"deep password",
				LockNote::Core::KdfMode::Scrypt);
		const LockNote::Core::FileResult opened =
			LockNote::Core::FileDocumentService::OpenModernDocument(path, "deep password");

		::DeleteFileW(path.c_str());
		for (auto it = createdDirectories.rbegin(); it != createdDirectories.rend(); ++it)
		{
			::RemoveDirectoryW(it->c_str());
		}
		::RemoveDirectoryW(directory.c_str());

		return saved.succeeded &&
			opened.succeeded &&
			opened.document.plaintext == "deep path payload";
	}

	bool SettingsParseAndSerialize()
	{
		const std::map<std::string, std::string> values{
			{ "SIZEX", "900" },
			{ "SIZEY", "700" },
			{ "FONTSIZE", "14" },
			{ "TYPEFACE", "Consolas" },
			{ "LANGID", "1049" },
			{ "KDFMODE", "2" },
			{ "THEMEMODE", "1" }
		};

		const LockNote::Core::DocumentSettings settings =
			LockNote::Core::SettingsService::ParseDocumentSettings(values);
		const std::map<std::string, std::string> serialized =
			LockNote::Core::SettingsService::SerializeDocumentSettings(settings);

		const std::map<std::string, std::string> invalidValues{
			{ "FONTSIZE", "not-a-number" },
			{ "KDFMODE", "not-a-number" },
			{ "TYPEFACE", "" }
		};
		const LockNote::Core::DocumentSettings fallback =
			LockNote::Core::SettingsService::ParseDocumentSettings(invalidValues);

		return settings.windowWidth == 900 &&
			settings.windowHeight == 700 &&
			settings.fontSize == 14 &&
			settings.typeface == "Consolas" &&
			settings.languageId == 1049 &&
			settings.kdfMode == LockNote::Core::KdfMode::Pbkdf2Sha256 &&
			settings.themeMode == 1 &&
			serialized.at("KDFMODE") == "2" &&
			fallback.fontSize == 12 &&
			fallback.kdfMode == LockNote::Core::KdfMode::Scrypt &&
			fallback.typeface == "Lucida Console";
	}
}

#include "markdown_ranges.h"
#include "markdown_table.h"
#include "markdown_editing.h"
#include "recovery_draft.h"

int RunAesTests();

int main()
{
	int failures = RunAesTests();
	TestMarkdownRanges(failures);
	TestMarkdownTables(failures);
	TestMarkdownEditing(failures);
	TestRecoveryDraft(failures);
	for (std::string_view saved : { "a\rb\rc\rd", "a\r\nb\nc\rd", "a\nb\nc\nd", "a\r\nb\r\nc\r\nd" })
	{
		std::string normalized = "a\r\nb\r\nc\r\nd";
		LockNote::Text::LineEndings(saved).restore(normalized);
		Expect(normalized == saved &&
			LockNote::Text::LineEndings(saved).fits(L"a\rb\rc\rd", saved.size()) &&
			!LockNote::Text::LineEndings(saved).fits(L"a\rb\rc\rd", saved.size() - 1),
			"Editor round-trip and size limit respect original line endings", failures);
	}
	TestPlainTextImport(failures);
#ifndef _DEBUG
	// Produced with the Release AESLayer from steganos-oss/locknote2@4d5aef9.
	const auto original = LockNote::Core::CryptoService::DecryptFromHex(
		"A7E23FF5B5BA642DC0A8FD7A793EAE58ECB3CF31608690759319C757BD9CC1FD"
		"CE0661047BC736B83DA50902BAD8C89B40E13505E120D94524365272AF4C7624"
		"06FBC415055104422479EB88A993F9BD362E0A164EBC3A5DD121DC749FC10A10", "compatibility test");
	Expect(original.succeeded && original.value == "Legacy LockNote sample", "upstream EXE payload", failures);
#endif
	Expect(RoundTripHex(LockNote::Core::KdfMode::Scrypt), "core hex roundtrip with scrypt", failures);
	Expect(RoundTripHex(LockNote::Core::KdfMode::Pbkdf2Sha256), "core hex roundtrip with PBKDF2-SHA256", failures);
	Expect(WrongPasswordIsRejected(), "wrong password rejected without plaintext", failures);
	Expect(TamperIsRejected(), "tampered ciphertext rejected", failures);
	Expect(!LockNote::Core::CryptoService::DecryptFromHex("ABC", "password").succeeded, "odd hex rejected", failures);
	Expect(ModernDocumentRoundTrip(), "modern .ln2 document roundtrip", failures);
	Expect(ForgedKdfMetadataIsRejected(), "forged .ln2 KDF metadata rejected", failures);
	Expect(DuplicateDocumentHeadersAreRejected(), "duplicate .ln2 headers rejected", failures);
	Expect(CrLfDocumentRoundTrip(), "CRLF .ln2 document roundtrip", failures);
	Expect(!LockNote::Core::ModernDocumentService::TryParseDocument("bad header\nPayload-Hex: AA\n").has_value(), "invalid document header rejected", failures);
	Expect(LockNote::Core::CryptoService::IsPlaintextSizeSupported(LockNote::Core::CryptoService::MaxSupportedPlaintextBytes()), "max supported plaintext accepted", failures);
	Expect(!LockNote::Core::CryptoService::IsPlaintextSizeSupported(LockNote::Core::CryptoService::MaxSupportedPlaintextBytes() + 1), "oversized plaintext rejected by guard", failures);
	Expect(LockNote::Core::CryptoService::IsEncryptedHexSizeSupported(LockNote::Core::CryptoService::MaxSupportedEncryptedHexChars()), "max supported ciphertext accepted", failures);
	Expect(!LockNote::Core::CryptoService::IsEncryptedHexSizeSupported(LockNote::Core::CryptoService::MaxSupportedEncryptedHexChars() + 1), "oversized ciphertext rejected by guard", failures);
	Expect(LockNote::Core::ModernDocumentService::IsDocumentSizeSupported(LockNote::Core::ModernDocumentService::MaxSupportedDocumentBytes()), "max supported document accepted", failures);
	Expect(!LockNote::Core::ModernDocumentService::IsDocumentSizeSupported(LockNote::Core::ModernDocumentService::MaxSupportedDocumentBytes() + 1), "oversized document rejected by guard", failures);
	Expect(ModernDocumentFileRoundTrip(), "modern .ln2 file save/open roundtrip", failures);
	Expect(SaveRejectsUnsupportedExtension(), "modern save rejects plaintext extension", failures);
	Expect(SaveToMissingDirectoryFails(), "modern save to missing directory fails before replace", failures);
	Expect(SaveOverwritesExistingTarget(), "modern save overwrites existing target after verification", failures);
	Expect(SaveToDeepExtendedPath(), "modern save supports deep extended path", failures);
	Expect(SettingsParseAndSerialize(), "document settings parse and serialize", failures);

	if (failures != 0)
	{
		std::cout << "Core contract smoke tests failed: " << failures << '\n';
		return 1;
	}

	std::cout << "All core contract smoke tests passed." << '\n';
	return 0;
}
