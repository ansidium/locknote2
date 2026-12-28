#pragma once

// Both shell invocation and drag-and-drop create new encrypted copies.
// Existing files (including a LockNote with the same base name) stay intact.
inline void ImportTextFiles(HWND owner, const std::vector<std::wstring>& paths, bool dark)
{
	if (paths.empty() || Utils::ShowNoteMessage(owner, WSTR(IDS_ASK_CONVERT_FILES),
		MB_YESNO | MB_ICONQUESTION, dark) != IDYES)
		return;

	int converted = 0;
	std::string password;
	for (const auto& path : paths)
	{
		const auto filename = wstring_to_utf8(path);
		if (!Utils::IsPlainTextPath(filename))
		{
			auto message = WSTR(IDS_CANT_CONVERT);
			const auto pos = message.find(L"%s");
			if (pos != std::wstring::npos)
				message.replace(pos, 2, path);
			Utils::ShowNoteMessage(owner, message, MB_OK | MB_ICONERROR, dark);
			continue;
		}
		std::string text;
		if (!Utils::LoadTextFromFile(filename, text))
		{
			Utils::ShowNoteMessage(owner, WSTR(IDS_OPEN_FAILED), MB_OK | MB_ICONERROR, dark);
			continue;
		}
		if (password.empty())
		{
			password = GetNewPasswordDlg(owner, dark);
			if (password.empty())
				break;
		}
		const auto output = filename.substr(0, filename.rfind('.')) + ".exe";
		if (Utils::SaveTextToFile(output, text, password, owner, nullptr, dark))
			++converted;
		else
			Utils::ShowNoteMessage(owner, WSTR(IDS_SAVE_FAILED), MB_OK | MB_ICONERROR, dark);
	}
	CryptoPP::SecureWipeBuffer(password.data(), password.size());
	if (converted)
	{
		std::array<wchar_t, 256> message{};
		swprintf_s(message.data(), message.size(), WSTR(IDS_CONVERT_DONE).c_str(), converted);
		Utils::ShowNoteMessage(owner, message.data(), MB_OK | MB_ICONINFORMATION, dark);
	}
}
