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

int RunAesTests();

int main()
{
	int failures = RunAesTests();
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
