#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace LockNote::Core
{
	enum class KdfMode : unsigned char
	{
		Scrypt = 1,
		Pbkdf2Sha256 = 2
	};

	struct CryptoResult
	{
		bool succeeded{ false };
		std::string value;
		std::string errorCode;

		static CryptoResult Success(std::string result);
		static CryptoResult Failure(std::string error);
	};

	struct ModernDocument
	{
		KdfMode kdfMode{ KdfMode::Scrypt };
		std::string encryptedHex;
	};

	struct DocumentResult
	{
		bool succeeded{ false };
		std::string plaintext;
		KdfMode kdfMode{ KdfMode::Scrypt };
		std::string errorCode;
	};

	struct FileResult
	{
		bool succeeded{ false };
		std::string errorCode;
		std::string documentText;
		DocumentResult document;

		static FileResult Success();
		static FileResult Failure(std::string error);
	};

	struct DocumentSettings
	{
		int windowWidth{ 0 };
		int windowHeight{ 0 };
		int fontSize{ 12 };
		int languageId{ 0 };
		int themeMode{ 0 };
		KdfMode kdfMode{ KdfMode::Scrypt };
		std::string typeface{ "Lucida Console" };
	};

	KdfMode ParseKdfModeValue(int value);
	const char* ToStableString(KdfMode mode);

	class CryptoService
	{
	public:
		static size_t MaxSupportedPlaintextBytes();
		static bool IsPlaintextSizeSupported(size_t plaintextBytes);
		static size_t MaxSupportedEncryptedHexChars();
		static bool IsEncryptedHexSizeSupported(size_t encryptedHexChars);
		static CryptoResult EncryptToHex(std::string_view plaintext, std::string_view password, KdfMode mode);
		static CryptoResult DecryptFromHex(std::string_view encryptedHex, std::string_view password);
	};

	class ModernDocumentService
	{
	public:
		static constexpr std::string_view Extension = ".ln2";
		static constexpr std::string_view FormatId = "LockNote2 Document v1";

		static size_t MaxSupportedDocumentBytes();
		static bool IsDocumentSizeSupported(size_t documentBytes);
		static std::string SerializeDocument(const ModernDocument& document);
		static std::optional<ModernDocument> TryParseDocument(std::string_view documentText);
		static CryptoResult EncryptToDocument(std::string_view plaintext, std::string_view password, KdfMode mode);
		static DocumentResult DecryptDocument(std::string_view documentText, std::string_view password);
	};

	class FileDocumentService
	{
	public:
		static bool HasModernDocumentExtension(const std::wstring& path);
		static bool HasPlainTextExtension(const std::wstring& path);
		static FileResult ReadAllText(const std::wstring& path);
		// Plain text is kept as UTF-8. A zero fallback selects the current Windows ANSI code page.
		static FileResult ImportPlainText(const std::wstring& path, unsigned int fallbackCodePage = 0);
		static FileResult ExportPlainText(const std::wstring& path, const std::string& utf8);
		static FileResult OpenModernDocument(const std::wstring& path, std::string_view password);
		// nullopt allows replacement, an empty view requires a new file, otherwise match the saved bytes.
		static FileResult SaveModernDocument(
			const std::wstring& path,
			std::string_view plaintext,
			std::string_view password,
			KdfMode mode,
			std::optional<std::string_view> expectedDocument = std::nullopt);
	};

	class SettingsService
	{
	public:
		static std::optional<int> TryParseInteger(std::string_view value);
		static DocumentSettings ParseDocumentSettings(const std::map<std::string, std::string>& values);
		static std::map<std::string, std::string> SerializeDocumentSettings(const DocumentSettings& settings);
	};
}
