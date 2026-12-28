#include "LockNoteCore.h"

#include "../../aeslayer.h"

#include "cryptopp/filters.h"
#include "cryptopp/hex.h"
#include "cryptopp/misc.h"
#include "cryptopp/osrng.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "../../FileVersion.h"
#include "../../utf8unicode.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cwctype>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace LockNote::Core
{
	namespace
	{
		constexpr size_t kProductPlaintextLimitBytes = 64ULL * 1024ULL * 1024ULL;
		constexpr size_t kDocumentHeaderBudgetBytes = 1024;
		constexpr unsigned char kFormatMagic[] = { 'L', 'N', '2', 0x02 };
		constexpr wchar_t kTempFilePrefix[] = L"LN2";

		template <typename Action>
		class ScopeExit
		{
		public:
			explicit ScopeExit(Action action) noexcept
				: m_action(std::move(action))
			{
			}

			~ScopeExit() noexcept
			{
				if (m_active)
				{
					m_action();
				}
			}

			ScopeExit(const ScopeExit&) = delete;
			ScopeExit& operator=(const ScopeExit&) = delete;

		private:
			Action m_action;
			bool m_active{ true };
		};

		template <typename Action>
		ScopeExit<Action> MakeScopeExit(Action action) noexcept
		{
			return ScopeExit<Action>(std::move(action));
		}

		CryptoPP::AESLayer::KdfMode ToAesKdfMode(const KdfMode mode)
		{
			return mode == KdfMode::Pbkdf2Sha256
				? CryptoPP::AESLayer::KdfMode::Pbkdf2Sha256
				: CryptoPP::AESLayer::KdfMode::Scrypt;
		}

		bool IsHexString(const std::string_view value)
		{
			return (value.size() % 2) == 0 &&
				std::all_of(
					value.begin(),
					value.end(),
					[](const char ch)
					{
						return std::isxdigit(static_cast<unsigned char>(ch)) != 0;
					});
		}

		void WipeString(std::string& value)
		{
			if (!value.empty())
			{
				CryptoPP::SecureWipeBuffer(value.data(), value.size());
				value.clear();
			}
		}

		void WipeBytes(std::vector<CryptoPP::byte>& value)
		{
			if (!value.empty())
			{
				CryptoPP::SecureWipeBuffer(value.data(), value.size());
				value.clear();
			}
		}

		std::string TrimTrailingCarriageReturn(std::string value)
		{
			if (!value.empty() && value.back() == '\r')
			{
				value.pop_back();
			}
			return value;
		}

		std::optional<KdfMode> ParseStableKdfMode(const std::string_view value)
		{
			if (value == "scrypt" || value == "1")
			{
				return KdfMode::Scrypt;
			}
			if (value == "pbkdf2-sha256" || value == "2")
			{
				return KdfMode::Pbkdf2Sha256;
			}
			return std::nullopt;
		}

		CryptoResult DecodeHex(std::string_view encryptedHex, std::vector<CryptoPP::byte>& cipher);

		bool StartsWithModernPayloadHeader(const std::vector<CryptoPP::byte>& cipher)
		{
			return cipher.size() >= CryptoPP::AESLayer::FORMAT_HEADER_SIZE &&
				std::equal(std::begin(kFormatMagic), std::end(kFormatMagic), cipher.begin());
		}

		bool EncryptedPayloadMatchesKdfMode(const std::string_view encryptedHex, const KdfMode expectedMode)
		{
			std::vector<CryptoPP::byte> cipher;
			CryptoResult decoded = DecodeHex(encryptedHex, cipher);
			if (!decoded.succeeded)
			{
				return false;
			}
			[[maybe_unused]] const auto wipeCipher = MakeScopeExit([&cipher]() noexcept { WipeBytes(cipher); });

			if (StartsWithModernPayloadHeader(cipher))
			{
				const CryptoPP::byte modeByte = cipher[CryptoPP::AESLayer::FORMAT_HEADER_SIZE - 1];
				return modeByte == static_cast<CryptoPP::byte>(expectedMode);
			}

			return expectedMode == KdfMode::Scrypt;
		}

		CryptoResult DecodeHex(std::string_view encryptedHex, std::vector<CryptoPP::byte>& cipher)
		{
			if (encryptedHex.empty())
			{
				return CryptoResult::Failure("empty-ciphertext");
			}
			if (!CryptoService::IsEncryptedHexSizeSupported(encryptedHex.size()))
			{
				return CryptoResult::Failure("ciphertext-too-large");
			}
			if (!IsHexString(encryptedHex))
			{
				return CryptoResult::Failure("invalid-hex");
			}

			try
			{
				cipher.assign(encryptedHex.size() / 2, 0);
				CryptoPP::HexDecoder hex(new CryptoPP::ArraySink(cipher.data(), cipher.size()));
				hex.Put(reinterpret_cast<const CryptoPP::byte*>(encryptedHex.data()), encryptedHex.size());
				hex.MessageEnd();
				return CryptoResult::Success({});
			}
			catch (const CryptoPP::Exception&)
			{
				cipher.clear();
				return CryptoResult::Failure("invalid-hex");
			}
		}

		std::wstring ToLowerPath(std::wstring value)
		{
			std::transform(
				value.begin(),
				value.end(),
				value.begin(),
				[](const wchar_t ch)
				{
					return static_cast<wchar_t>(towlower(ch));
				});
			return value;
		}

		bool IsValidUtf8(std::string_view input)
		{
			// A size query validates UTF-8 without allocating a second copy of the note.
			return input.empty() || ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, input.data(),
				static_cast<int>(input.size()), nullptr, 0) > 0;
		}

		bool ReadWholeFile(const std::wstring& path, std::string& text, std::string& errorCode,
			size_t byteLimit = ModernDocumentService::MaxSupportedDocumentBytes())
		{
			text.clear();
			HANDLE hFile = ::CreateFileW(
				path.c_str(),
				GENERIC_READ,
				FILE_SHARE_READ,
				nullptr,
				OPEN_EXISTING,
				FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN,
				nullptr);
			if (hFile == INVALID_HANDLE_VALUE)
			{
				errorCode = "open-read-failed";
				return false;
			}

			LARGE_INTEGER fileSize{};
			if (!::GetFileSizeEx(hFile, &fileSize) || fileSize.QuadPart < 0)
			{
				::CloseHandle(hFile);
				errorCode = "size-read-failed";
				return false;
			}
			if (static_cast<unsigned long long>(fileSize.QuadPart) > byteLimit)
			{
				::CloseHandle(hFile);
				errorCode = "document-too-large";
				return false;
			}

			text.resize(static_cast<size_t>(fileSize.QuadPart), '\0');
			size_t remaining = text.size();
			char* cursor = text.data();
			while (remaining > 0)
			{
				const DWORD chunk = static_cast<DWORD>((std::min)(remaining, static_cast<size_t>((std::numeric_limits<DWORD>::max)())));
				DWORD read = 0;
				if (!::ReadFile(hFile, cursor, chunk, &read, nullptr) || read == 0)
				{
					::CloseHandle(hFile);
					errorCode = "read-failed";
					text.clear();
					return false;
				}
				cursor += read;
				remaining -= read;
			}

			if (!::CloseHandle(hFile))
			{
				errorCode = "close-read-failed";
				text.clear();
				return false;
			}
			return true;
		}

		bool WriteWholeFileWithFlush(HANDLE hFile, const std::string& text, std::string& errorCode)
		{
			size_t remaining = text.size();
			const char* cursor = text.data();
			while (remaining > 0)
			{
				const DWORD chunk = static_cast<DWORD>((std::min)(remaining, static_cast<size_t>((std::numeric_limits<DWORD>::max)())));
				DWORD written = 0;
				if (!::WriteFile(hFile, cursor, chunk, &written, nullptr) || written != chunk)
				{
					::CloseHandle(hFile);
					errorCode = "write-failed";
					return false;
				}
				cursor += written;
				remaining -= written;
			}

			if (!::FlushFileBuffers(hFile))
			{
				::CloseHandle(hFile);
				errorCode = "flush-failed";
				return false;
			}
			if (!::CloseHandle(hFile))
			{
				errorCode = "close-write-failed";
				return false;
			}
			return true;
		}

		bool GetFullPathAndDirectory(
			const std::wstring& targetPath,
			std::wstring& targetFullPath,
			std::wstring& targetDirectory)
		{
			targetFullPath.clear();
			targetDirectory.clear();
			if (targetPath.empty())
			{
				return false;
			}

			const DWORD required = ::GetFullPathNameW(targetPath.c_str(), 0, nullptr, nullptr);
			if (required == 0)
			{
				return false;
			}

			std::vector<wchar_t> buffer(required + 1, L'\0');
			const DWORD written = ::GetFullPathNameW(
				targetPath.c_str(),
				static_cast<DWORD>(buffer.size()),
				buffer.data(),
				nullptr);
			if (written == 0 || written >= buffer.size())
			{
				return false;
			}

			targetFullPath = buffer.data();
			targetDirectory = targetFullPath;
			const size_t slashPos = targetDirectory.find_last_of(L"\\/");
			if (slashPos == std::wstring::npos)
			{
				return false;
			}
			targetDirectory.resize(slashPos + 1);
			return true;
		}

		HANDLE CreateTempSibling(const std::wstring& targetDirectory, std::wstring& tempPath)
		{
			tempPath.clear();
			CryptoPP::AutoSeededRandomPool rng;

			for (int attempt = 0; attempt < 32; ++attempt)
			{
				std::array<CryptoPP::byte, 16> randomBytes{};
				rng.GenerateBlock(randomBytes.data(), randomBytes.size());

				std::wstring candidate = targetDirectory;
				candidate += kTempFilePrefix;
				constexpr wchar_t hexChars[] = L"0123456789ABCDEF";
				for (const CryptoPP::byte value : randomBytes)
				{
					candidate.push_back(hexChars[(value >> 4) & 0x0F]);
					candidate.push_back(hexChars[value & 0x0F]);
				}
				candidate += L".tmp";

				HANDLE hFile = ::CreateFileW(
					candidate.c_str(),
					GENERIC_WRITE,
					0,
					nullptr,
					CREATE_NEW,
					FILE_ATTRIBUTE_NOT_CONTENT_INDEXED | FILE_FLAG_SEQUENTIAL_SCAN,
					nullptr);
				if (hFile != INVALID_HANDLE_VALUE)
				{
					tempPath = std::move(candidate);
					return hFile;
				}

				const DWORD lastError = ::GetLastError();
				if (lastError != ERROR_FILE_EXISTS && lastError != ERROR_ALREADY_EXISTS)
				{
					return INVALID_HANDLE_VALUE;
				}
			}

			return INVALID_HANDLE_VALUE;
		}

		bool ReplaceFileWithTemp(const std::wstring& tempPath, const std::wstring& targetFullPath, bool createOnly = false)
		{
			return ::MoveFileExW(
				tempPath.c_str(),
				targetFullPath.c_str(),
				MOVEFILE_WRITE_THROUGH | (createOnly ? 0 : MOVEFILE_REPLACE_EXISTING)) ? true : false;
		}
	}

	CryptoResult CryptoResult::Success(std::string result)
	{
		CryptoResult success;
		success.succeeded = true;
		success.value = std::move(result);
		return success;
	}

	CryptoResult CryptoResult::Failure(std::string error)
	{
		CryptoResult failure;
		failure.succeeded = false;
		failure.errorCode = std::move(error);
		return failure;
	}

	FileResult FileResult::Success()
	{
		FileResult result;
		result.succeeded = true;
		return result;
	}

	FileResult FileResult::Failure(std::string error)
	{
		FileResult result;
		result.succeeded = false;
		result.errorCode = std::move(error);
		return result;
	}

	KdfMode ParseKdfModeValue(const int value)
	{
		return value == static_cast<int>(KdfMode::Pbkdf2Sha256)
			? KdfMode::Pbkdf2Sha256
			: KdfMode::Scrypt;
	}

	const char* ToStableString(const KdfMode mode)
	{
		return mode == KdfMode::Pbkdf2Sha256 ? "pbkdf2-sha256" : "scrypt";
	}

	size_t CryptoService::MaxSupportedPlaintextBytes()
	{
		constexpr unsigned int cryptoOverhead =
			CryptoPP::AESLayer::MINIMUM_CIPHERTEXT_LENGTH +
			CryptoPP::AESLayer::MAX_PADDING_BYTES;
		constexpr size_t aesLayerLimit = static_cast<size_t>((std::numeric_limits<unsigned int>::max)() - cryptoOverhead);
		return (std::min)(aesLayerLimit, kProductPlaintextLimitBytes);
	}

	bool CryptoService::IsPlaintextSizeSupported(const size_t plaintextBytes)
	{
		return plaintextBytes <= MaxSupportedPlaintextBytes();
	}

	size_t CryptoService::MaxSupportedEncryptedHexChars()
	{
		return static_cast<size_t>(CryptoPP::AESLayer::MaxCiphertextLen(static_cast<unsigned int>(MaxSupportedPlaintextBytes()))) * 2ULL;
	}

	bool CryptoService::IsEncryptedHexSizeSupported(const size_t encryptedHexChars)
	{
		return encryptedHexChars <= MaxSupportedEncryptedHexChars();
	}

	CryptoResult CryptoService::EncryptToHex(
		const std::string_view plaintext,
		const std::string_view password,
		const KdfMode mode)
	{
		if (!IsPlaintextSizeSupported(plaintext.size()))
		{
			return CryptoResult::Failure("plaintext-too-large");
		}

		try
		{
			std::string passwordCopy(password);
			std::string plaintextCopy(plaintext);
			[[maybe_unused]] auto wipePassword = MakeScopeExit([&passwordCopy]() noexcept { WipeString(passwordCopy); });
			[[maybe_unused]] auto wipePlaintext = MakeScopeExit([&plaintextCopy]() noexcept { WipeString(plaintextCopy); });
			CryptoPP::AutoSeededRandomPool rng;
			CryptoPP::AESLayer::EncryptionOptions options;
			options.m_kdfMode = ToAesKdfMode(mode);

			std::vector<CryptoPP::byte> cipher(
				CryptoPP::AESLayer::MaxCiphertextLen(static_cast<unsigned int>(plaintextCopy.size())),
				0);
			const unsigned int cipherLen = CryptoPP::AESLayer::Encrypt(
				rng,
				passwordCopy,
				cipher.data(),
				plaintextCopy,
				options);
			cipher.resize(cipherLen);
			[[maybe_unused]] auto wipeCipher = MakeScopeExit([&cipher]() noexcept { WipeBytes(cipher); });

			std::string encryptedHex;
			CryptoPP::HexEncoder hex(new CryptoPP::StringSink(encryptedHex));
			hex.Put(cipher.data(), cipher.size());
			hex.MessageEnd();

			return CryptoResult::Success(std::move(encryptedHex));
		}
		catch (const CryptoPP::Exception&)
		{
			return CryptoResult::Failure("encrypt-failed");
		}
	}

	CryptoResult CryptoService::DecryptFromHex(
		const std::string_view encryptedHex,
		const std::string_view password)
	{
		std::vector<CryptoPP::byte> cipher;
		CryptoResult decoded = DecodeHex(encryptedHex, cipher);
		if (!decoded.succeeded)
		{
			return decoded;
		}

		try
		{
			std::string passwordCopy(password);
			std::vector<CryptoPP::byte> plaintext(cipher.size(), 0);
			[[maybe_unused]] auto wipeCipher = MakeScopeExit([&cipher]() noexcept { WipeBytes(cipher); });
			[[maybe_unused]] auto wipePassword = MakeScopeExit([&passwordCopy]() noexcept { WipeString(passwordCopy); });
			[[maybe_unused]] auto wipePlaintext = MakeScopeExit([&plaintext]() noexcept { WipeBytes(plaintext); });
			const CryptoPP::ConstByteArrayParameter input(static_cast<const CryptoPP::byte*>(cipher.data()), cipher.size());
			const CryptoPP::DecodingResult result = CryptoPP::AESLayer::Decrypt(
				passwordCopy,
				plaintext.data(),
				input);
			if (!result.isValidCoding)
			{
				return CryptoResult::Failure("decrypt-failed");
			}

			std::string value(reinterpret_cast<const char*>(plaintext.data()), result.messageLength);
			return CryptoResult::Success(std::move(value));
		}
		catch (const CryptoPP::Exception&)
		{
			return CryptoResult::Failure("decrypt-failed");
		}
	}

	size_t ModernDocumentService::MaxSupportedDocumentBytes()
	{
		return CryptoService::MaxSupportedEncryptedHexChars() + kDocumentHeaderBudgetBytes;
	}

	bool ModernDocumentService::IsDocumentSizeSupported(const size_t documentBytes)
	{
		return documentBytes <= MaxSupportedDocumentBytes();
	}

	std::string ModernDocumentService::SerializeDocument(const ModernDocument& document)
	{
		std::ostringstream stream;
		stream << FormatId << '\n';
		stream << "KdfMode: " << ToStableString(document.kdfMode) << '\n';
		stream << "Payload-Hex: " << document.encryptedHex << '\n';
		return stream.str();
	}

	std::optional<ModernDocument> ModernDocumentService::TryParseDocument(const std::string_view documentText)
	{
		if (!IsDocumentSizeSupported(documentText.size()))
		{
			return std::nullopt;
		}

		std::istringstream stream{ std::string(documentText) };
		std::string line;

		if (!std::getline(stream, line) || TrimTrailingCarriageReturn(line) != FormatId)
		{
			return std::nullopt;
		}

		ModernDocument document;
		bool hasKdfMode = false;
		bool hasPayload = false;
		while (std::getline(stream, line))
		{
			line = TrimTrailingCarriageReturn(std::move(line));
			constexpr std::string_view kdfPrefix = "KdfMode: ";
			constexpr std::string_view payloadPrefix = "Payload-Hex: ";
			if (line.compare(0, kdfPrefix.size(), kdfPrefix) == 0)
			{
				if (hasKdfMode)
				{
					return std::nullopt;
				}
				const std::string_view value(line.data() + kdfPrefix.size(), line.size() - kdfPrefix.size());
				std::optional<KdfMode> parsed = ParseStableKdfMode(value);
				if (!parsed)
				{
					return std::nullopt;
				}
				document.kdfMode = *parsed;
				hasKdfMode = true;
			}
			else if (line.compare(0, payloadPrefix.size(), payloadPrefix) == 0)
			{
				if (hasPayload)
				{
					return std::nullopt;
				}
				document.encryptedHex = line.substr(payloadPrefix.size());
				hasPayload = true;
			}
		}

		if (!hasKdfMode || !hasPayload || document.encryptedHex.empty() || !IsHexString(document.encryptedHex))
		{
			return std::nullopt;
		}
		return document;
	}

	CryptoResult ModernDocumentService::EncryptToDocument(
		const std::string_view plaintext,
		const std::string_view password,
		const KdfMode mode)
	{
		CryptoResult encrypted = CryptoService::EncryptToHex(plaintext, password, mode);
		if (!encrypted.succeeded)
		{
			return encrypted;
		}

		ModernDocument document;
		document.kdfMode = mode;
		document.encryptedHex = std::move(encrypted.value);
		return CryptoResult::Success(SerializeDocument(document));
	}

	DocumentResult ModernDocumentService::DecryptDocument(
		const std::string_view documentText,
		const std::string_view password)
	{
		std::optional<ModernDocument> document = TryParseDocument(documentText);
		if (!document)
		{
			return DocumentResult{ false, {}, KdfMode::Scrypt, "invalid-document" };
		}
		if (!EncryptedPayloadMatchesKdfMode(document->encryptedHex, document->kdfMode))
		{
			return DocumentResult{ false, {}, document->kdfMode, "kdf-metadata-mismatch" };
		}

		CryptoResult decrypted = CryptoService::DecryptFromHex(document->encryptedHex, password);
		if (!decrypted.succeeded)
		{
			return DocumentResult{ false, {}, document->kdfMode, decrypted.errorCode };
		}

		return DocumentResult{ true, std::move(decrypted.value), document->kdfMode, {} };
	}

	bool FileDocumentService::HasModernDocumentExtension(const std::wstring& path)
	{
		const std::wstring lowerPath = ToLowerPath(path);
		const std::wstring extension(ModernDocumentService::Extension.begin(), ModernDocumentService::Extension.end());
		return lowerPath.size() >= extension.size() &&
			lowerPath.compare(lowerPath.size() - extension.size(), extension.size(), extension) == 0;
	}

	FileResult FileDocumentService::ReadAllText(const std::wstring& path)
	{
		std::string text;
		std::string errorCode;
		if (!ReadWholeFile(path, text, errorCode))
		{
			return FileResult::Failure(errorCode);
		}

		FileResult result = FileResult::Success();
		result.documentText = std::move(text);
		return result;
	}

	bool FileDocumentService::HasPlainTextExtension(const std::wstring& path)
	{
		const auto lower = ToLowerPath(path);
		return lower.find(L'\0') == std::wstring::npos && (lower.ends_with(L".txt") || lower.ends_with(L".md"));
	}

	FileResult FileDocumentService::ImportPlainText(const std::wstring& path, const unsigned int fallbackCodePage)
	{
		if (!HasPlainTextExtension(path))
			return FileResult::Failure("unsupported-extension");

		std::string bytes, error;
		[[maybe_unused]] const auto wipeBytes = MakeScopeExit([&bytes]() noexcept { WipeString(bytes); });
		if (!ReadWholeFile(path, bytes, error, kProductPlaintextLimitBytes))
			return FileResult::Failure(error);

		// A BOM is authoritative. Never reinterpret damaged Unicode as legacy ANSI.
		std::string_view input(bytes);
		const bool little = input.starts_with("\xFF\xFE");
		const bool big = input.starts_with("\xFE\xFF");
		std::wstring wide;
		if (little || big)
		{
			input.remove_prefix(2);
			if (input.size() % 2 != 0)
				return FileResult::Failure("invalid-utf16");
			wide.resize(input.size() / 2);
			for (size_t i = 0; i < wide.size(); ++i)
			{
				const auto first = static_cast<unsigned char>(input[2 * i]);
				const auto second = static_cast<unsigned char>(input[2 * i + 1]);
				wide[i] = static_cast<wchar_t>(little ? first | (second << 8) : (first << 8) | second);
			}
		}
		else
		{
			const bool tagged = input.starts_with("\xEF\xBB\xBF");
			if (tagged)
				input.remove_prefix(3);
			if (input.find('\0') != std::string_view::npos)
				return FileResult::Failure("embedded-nul");
			if (IsValidUtf8(input))
			{
				if (tagged)
					bytes.erase(0, 3);
				auto result = FileResult::Success();
				result.documentText = std::move(bytes);
				return result;
			}
			if (tagged || fallbackCodePage == CP_UTF8)
				return FileResult::Failure("invalid-utf8");
			wide = Text::ToWide(input, fallbackCodePage, MB_ERR_INVALID_CHARS);
		}

		[[maybe_unused]] auto wipeWide = MakeScopeExit([&wide]() noexcept {
			SecureZeroMemory(wide.data(), wide.size() * sizeof(wchar_t));
		});
		if ((!input.empty() && wide.empty()) || wide.find(L'\0') != std::wstring::npos)
			return FileResult::Failure("invalid-text");
		auto result = FileResult::Success();
		result.documentText = Text::ToUtf8(wide, WC_ERR_INVALID_CHARS, kProductPlaintextLimitBytes);
		if (!wide.empty() && result.documentText.empty())
			return FileResult::Failure("invalid-or-oversized-text");
		return result;
	}

	FileResult FileDocumentService::ExportPlainText(const std::wstring& path, const std::string& utf8)
	{
		if (!HasPlainTextExtension(path))
			return FileResult::Failure("unsupported-extension");
		if (utf8.size() > kProductPlaintextLimitBytes || utf8.find('\0') != std::string::npos ||
			!IsValidUtf8(utf8))
			return FileResult::Failure("invalid-or-oversized-text");

		std::wstring target, directory, temp;
		if (!GetFullPathAndDirectory(path, target, directory))
			return FileResult::Failure("invalid-path");
		const HANDLE file = CreateTempSibling(directory, temp);
		if (file == INVALID_HANDLE_VALUE)
			return FileResult::Failure("temp-create-failed");
		std::string check, error;
		[[maybe_unused]] const auto cleanup = MakeScopeExit([&]() noexcept {
			WipeString(check);
			if (!temp.empty())
				::DeleteFileW(temp.c_str());
		});
		if (!WriteWholeFileWithFlush(file, utf8, error) ||
			!ReadWholeFile(temp, check, error, kProductPlaintextLimitBytes))
			return FileResult::Failure(error);
		if (check != utf8 || !ReplaceFileWithTemp(temp, target))
			return FileResult::Failure("export-failed");
		temp.clear();
		return FileResult::Success();
	}

	FileResult FileDocumentService::OpenModernDocument(const std::wstring& path, const std::string_view password)
	{
		FileResult read = ReadAllText(path);
		if (!read.succeeded)
		{
			return read;
		}

		DocumentResult document = ModernDocumentService::DecryptDocument(read.documentText, password);
		if (!document.succeeded)
		{
			FileResult failed = FileResult::Failure(document.errorCode);
			failed.document = std::move(document);
			return failed;
		}

		read.document = std::move(document);
		return read;
	}

	FileResult FileDocumentService::SaveModernDocument(
		const std::wstring& path,
		const std::string_view plaintext,
		const std::string_view password,
		const KdfMode mode,
		const std::optional<std::string_view> expectedDocument)
	{
		if (!HasModernDocumentExtension(path))
		{
			return FileResult::Failure("unsupported-extension");
		}

		// Record identity before the KDF. A different file with the same bytes is still a replacement.
		const bool createOnly = expectedDocument && expectedDocument->empty();
		std::optional<Utils::FileVersion> expectedVersion;
		if (expectedDocument && !createOnly)
		{
			expectedVersion = Utils::ReadFileVersion(path, true);
			if (!expectedVersion)
				return FileResult::Failure("document-changed");
		}

		CryptoResult encrypted = ModernDocumentService::EncryptToDocument(plaintext, password, mode);
		if (!encrypted.succeeded)
		{
			return FileResult::Failure(encrypted.errorCode);
		}

		std::wstring targetFullPath;
		std::wstring targetDirectory;
		if (!GetFullPathAndDirectory(path, targetFullPath, targetDirectory))
		{
			return FileResult::Failure("invalid-path");
		}

		std::wstring tempPath;
		const HANDLE file = CreateTempSibling(targetDirectory, tempPath);
		if (file == INVALID_HANDLE_VALUE)
		{
			return FileResult::Failure("temp-create-failed");
		}
		[[maybe_unused]] const auto cleanupTemp = MakeScopeExit([&tempPath]() noexcept
			{
				if (!tempPath.empty())
				{
					::DeleteFileW(tempPath.c_str());
				}
			});

		std::string ioError;
		if (!WriteWholeFileWithFlush(file, encrypted.value, ioError))
		{
			return FileResult::Failure(ioError);
		}

		const auto staged = Utils::ReadFileVersion(tempPath, true);
		{
			std::string verifyText;
			if (!staged || !ReadWholeFile(tempPath, verifyText, ioError) || verifyText != encrypted.value)
			{
				return FileResult::Failure(ioError.empty() ? "verify-read-mismatch" : ioError);
			}

			DocumentResult verifyDocument = ModernDocumentService::DecryptDocument(verifyText, password);
			const bool matches = verifyDocument.succeeded && verifyDocument.plaintext == plaintext && verifyDocument.kdfMode == mode;
			WipeString(verifyDocument.plaintext);
			if (!matches)
			{
				return FileResult::Failure(verifyDocument.errorCode.empty() ? "verify-decrypt-mismatch" : verifyDocument.errorCode);
			}
		}

		if (Utils::ReadFileVersion(tempPath, true) != staged)
			return FileResult::Failure("verify-read-mismatch");

		// Avoid overwriting a newer version saved by another editor or a sync client.
		if (expectedVersion)
		{
			std::string current;
			if (Utils::ReadFileVersion(targetFullPath, true) != expectedVersion ||
				!ReadWholeFile(targetFullPath, current, ioError) || current != *expectedDocument ||
				Utils::ReadFileVersion(targetFullPath, true) != expectedVersion)
			{
				return FileResult::Failure("document-changed");
			}
		}

		if (!ReplaceFileWithTemp(tempPath, targetFullPath, createOnly))
		{
			return FileResult::Failure("replace-failed");
		}
		tempPath.clear();

		std::string finalText;
		if (!ReadWholeFile(targetFullPath, finalText, ioError) || finalText != encrypted.value)
		{
			return FileResult::Failure(ioError.empty() ? "post-replace-read-mismatch" : ioError);
		}

		DocumentResult finalDocument = ModernDocumentService::DecryptDocument(finalText, password);
		if (!finalDocument.succeeded || finalDocument.plaintext != plaintext || finalDocument.kdfMode != mode)
		{
			WipeString(finalDocument.plaintext);
			return FileResult::Failure(finalDocument.errorCode.empty() ? "post-replace-decrypt-mismatch" : finalDocument.errorCode);
		}
		WipeString(finalDocument.plaintext);

		FileResult result = FileResult::Success();
		result.documentText = std::move(encrypted.value);
		result.document = std::move(finalDocument);
		return result;
	}

	std::optional<int> SettingsService::TryParseInteger(const std::string_view value)
	{
		if (value.empty())
		{
			return std::nullopt;
		}

		int parsed = 0;
		const char* begin = value.data();
		const char* end = value.data() + value.size();
		const auto [parsedUntil, ec] = std::from_chars(begin, end, parsed);
		if (ec != std::errc{} || parsedUntil != end)
		{
			return std::nullopt;
		}
		return parsed;
	}

	DocumentSettings SettingsService::ParseDocumentSettings(const std::map<std::string, std::string>& values)
	{
		DocumentSettings settings;
		auto assignInt = [&values](const char* key, int& target)
			{
				const auto found = values.find(key);
				if (found == values.end())
				{
					return;
				}
				const std::optional<int> parsed = TryParseInteger(found->second);
				if (parsed)
				{
					target = *parsed;
				}
			};

		assignInt("SIZEX", settings.windowWidth);
		assignInt("SIZEY", settings.windowHeight);
		assignInt("FONTSIZE", settings.fontSize);
		assignInt("LANGID", settings.languageId);
		assignInt("THEMEMODE", settings.themeMode);

		const auto kdf = values.find("KDFMODE");
		if (kdf != values.end())
		{
			const std::optional<int> parsed = TryParseInteger(kdf->second);
			settings.kdfMode = parsed ? ParseKdfModeValue(*parsed) : KdfMode::Scrypt;
		}

		const auto typeface = values.find("TYPEFACE");
		if (typeface != values.end() && !typeface->second.empty())
		{
			settings.typeface = typeface->second;
		}

		return settings;
	}

	std::map<std::string, std::string> SettingsService::SerializeDocumentSettings(const DocumentSettings& settings)
	{
		return {
			{ "SIZEX", std::to_string(settings.windowWidth) },
			{ "SIZEY", std::to_string(settings.windowHeight) },
			{ "FONTSIZE", std::to_string(settings.fontSize) },
			{ "TYPEFACE", settings.typeface },
			{ "LANGID", std::to_string(settings.languageId) },
			{ "KDFMODE", std::to_string(static_cast<int>(settings.kdfMode)) },
			{ "THEMEMODE", std::to_string(settings.themeMode) }
		};
	}
}
