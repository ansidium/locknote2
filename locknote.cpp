// Steganos LockNote - self-modifying encrypted notepad
// Copyright (C) 2006-2023 Steganos GmbH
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

#include "stdafx.h"

#include <atlframe.h>
#include <atlctrls.h>
#include <atldlgs.h>
#include <algorithm>
#include <array>
#include <string>
#include <vector>

#include <atlfile.h>

#include "resource.h"

#include "locknoteView.h"
#include "AboutDlg.h"
#include "PasswordDlg.h"
#include "MainFrm.h"

CAppModule _Module;

namespace
{
	// Windows keeps the original image mapped until the editor exits. Only
	// two handles cross this boundary. No filenames or note data are accepted.
	int FinishSave()
	{
		auto parseHandle = [](const wchar_t* value)
		{
			return reinterpret_cast<HANDLE>(static_cast<uintptr_t>(wcstoull(value, nullptr, 10)));
		};
		const HANDLE editor = parseHandle(__wargv[2]);
		const HANDLE previous = parseHandle(__wargv[3]);
		DWORD flags{};
		if (!::GetHandleInformation(editor, &flags) || !(flags & HANDLE_FLAG_INHERIT) ||
			!::GetHandleInformation(previous, &flags) || !(flags & HANDLE_FLAG_INHERIT) ||
			::GetFileType(previous) != FILE_TYPE_DISK || !::GetProcessId(editor) ||
			::WaitForSingleObject(editor, 15000) != WAIT_OBJECT_0)
		{
			return 1;
		}
		FILE_DISPOSITION_INFO disposition{ TRUE };
		return ::SetFileInformationByHandle(previous, FileDispositionInfo, &disposition, sizeof(disposition)) ? 0 : 1;
	}

	void ReleasePreviousImage(const CMainFrame& frame)
	{
		if (!Utils::retiredImage.m_h || !frame.m_moduleVersion ||
			Utils::ReadFileVersion(frame.m_modulePath) != frame.m_moduleVersion)
		{
			return;
		}
		ATL::CHandle editor(::OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, TRUE, ::GetCurrentProcessId()));
		if (!editor.m_h || !::SetHandleInformation(Utils::retiredImage, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT))
		{
			return;
		}
		HANDLE handles[]{ editor, Utils::retiredImage };
		SIZE_T bytes = 0;
		::InitializeProcThreadAttributeList(nullptr, 1, 0, &bytes);
		std::vector<unsigned char> storage(bytes);
		STARTUPINFOEXW startup{};
		startup.StartupInfo.cb = sizeof(startup);
		startup.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
		if (!startup.lpAttributeList || !::InitializeProcThreadAttributeList(startup.lpAttributeList, 1, 0, &bytes))
		{
			return;
		}
		if (::UpdateProcThreadAttribute(startup.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
			handles, sizeof(handles), nullptr, nullptr))
		{
			std::wstring command = L"\"" + frame.m_modulePath + L"\" --finish-save " +
				std::to_wstring(reinterpret_cast<uintptr_t>(handles[0])) + L" " +
				std::to_wstring(reinterpret_cast<uintptr_t>(handles[1]));
			PROCESS_INFORMATION process{};
			if (::CreateProcessW(frame.m_modulePath.c_str(), command.data(), nullptr, nullptr, TRUE,
				EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr, &startup.StartupInfo, &process))
			{
				::CloseHandle(process.hThread);
				::CloseHandle(process.hProcess);
			}
		}
		::DeleteProcThreadAttributeList(startup.lpAttributeList);
	}
}

int Run(LPTSTR /*lpstrCmdLine*/ = NULL, int nCmdShow = SW_SHOWDEFAULT)
{
	TCHAR szModulePath[MAX_PATH] = {'\0'};
	const DWORD modulePathLength = ::GetModuleFileName(Utils::GetModuleHandle(), szModulePath, MAX_PATH);
	if (modulePathLength == 0 || modulePathLength >= MAX_PATH)
	{
		return -1;
	}

	CMessageLoop theLoop;
	_Module.AddMessageLoop(&theLoop);

	std::wstring documentPath;
	if (__argc == 2 && LockNote::Core::FileDocumentService::HasModernDocumentExtension(__wargv[1]))
	{
		std::wstring directory;
		if (!Utils::GetFullPathAndDirectory(__wargv[1], documentPath, directory))
		{
			Utils::MessageBox(nullptr, WSTR(IDS_OPEN_FAILED), MB_OK | MB_ICONERROR);
			return -1;
		}
	}
	else if (__argc > 1)
	{
		int nResult = Utils::MessageBox(NULL, WSTR(IDS_ASK_CONVERT_FILES), MB_YESNO | MB_ICONQUESTION);
		if (nResult == IDYES)
		{
			int nConverted = 0;
			std::string encryptPassword;
			for (int nIndex = 1; nIndex < __argc; nIndex++)
			{
#ifdef _UNICODE
				const std::string filename = wstring_to_utf8(__wargv[nIndex]);
#else
				const std::string filename = __argv[nIndex];
#endif
				if (HasExtension(filename, ".txt"))
				{
					std::string newfilename = filename.substr(0, filename.size() - 4);
					newfilename += ".exe";
					std::string text;
					std::string password;
					if (LoadTextFromFile(filename, text, password))
					{
						if (SaveTextToFile(newfilename, text, encryptPassword))
						{
							nConverted += 1;
						}
					}
				}
				else
				{
					std::array<wchar_t, 512> message{};
					const std::wstring wideFilename = utf8_to_wstring(filename);
					swprintf_s(message.data(), message.size(), WSTR(IDS_CANT_CONVERT).c_str(), wideFilename.c_str());
					Utils::MessageBox(NULL, message.data(), MB_OK | MB_ICONERROR);
				}
			}

			if (nConverted)
			{
				std::array<wchar_t, 256> message{};
				swprintf_s(message.data(), message.size(), WSTR(IDS_CONVERT_DONE).c_str(), nConverted);
				Utils::MessageBox(NULL, message.data(), MB_OK | MB_ICONINFORMATION);
			}
		}

		return 0;
	}

	std::string szFileMappingName = wstring_to_utf8(documentPath.empty() ? std::wstring(szModulePath) : documentPath);
	std::replace_if(
		szFileMappingName.begin(),
		szFileMappingName.end(),
		[](const char ch)
		{
			return ch == '\\' || ch == ':';
		},
		'_');

	CAtlFileMapping<HWND> fmSingleInstanceHWND;
	BOOL bAlreadyExisted = FALSE;
	if (FAILED(fmSingleInstanceHWND.MapSharedMem(sizeof(HWND), utf8_to_wstring(szFileMappingName).c_str(), &bAlreadyExisted)))
	{
		Utils::MessageBox(nullptr, WSTR(IDS_OPEN_FAILED), MB_OK | MB_ICONERROR);
		return -1;
	}
	if (bAlreadyExisted)
	{
		HWND hWndMain = *fmSingleInstanceHWND;
		::SetForegroundWindow(hWndMain);
		return 0;
	}

	std::string text;
	std::string data;
	std::string password;
	CMainFrame wndMain;
	wndMain.m_documentPath = documentPath;
	if (!documentPath.empty())
	{
		auto source = LockNote::Core::FileDocumentService::ReadAllText(documentPath);
		if (!source.succeeded)
		{
			Utils::MessageBox(nullptr, WSTR(IDS_OPEN_FAILED), MB_OK | MB_ICONERROR);
			return -1;
		}
		password = GetPasswordDlg();
		if (password.empty())
		{
			return -1;
		}
		auto opened = LockNote::Core::ModernDocumentService::DecryptDocument(source.documentText, password);
		if (!opened.succeeded || wstring_to_utf8(utf8_to_wstring(opened.plaintext)) != opened.plaintext)
		{
			Utils::MessageBox(nullptr, WSTR(IDS_OPEN_FAILED), MB_OK | MB_ICONERROR);
			return -1;
		}
		wndMain.m_documentSnapshot = std::move(source.documentText);
		wndMain.SetKdfMode(static_cast<int>(opened.kdfMode));
		text = std::move(opened.plaintext);
	}
	else if (Utils::LoadResource("CONTENT", "PAYLOAD", data) && !data.empty())
	{
		password = GetPasswordDlg();
		if (password.empty())
		{
			return -1;
		}
		if (!Utils::DecryptString(data, password, text))
		{
			MessageBox(NULL, WSTR(IDS_INVALID_PASSWORD), MB_OK | MB_ICONERROR);
			return -1;
		}
	}

	wndMain.m_password = std::move(password);
	wndMain.m_text = std::move(text);
	wndMain.m_modulePath = szModulePath;
	wndMain.m_moduleVersion = Utils::ReadFileVersion(szModulePath);

	// get window sizes from resource
	std::string strSizeX;
	std::string strSizeY;
	Utils::LoadResource("SIZEX", "INFORMATION", strSizeX);
	Utils::LoadResource("SIZEY", "INFORMATION", strSizeY);
	int parsedValue = 0;
	if (Utils::TryParseInt(strSizeX, parsedValue))
	{
		wndMain.m_nWindowSizeX = parsedValue;
	}
	if (Utils::TryParseInt(strSizeY, parsedValue))
	{
		wndMain.m_nWindowSizeY = parsedValue;
	}

	// get font size
	std::string fontsize;
	Utils::LoadResource("FONTSIZE", "INFORMATION", fontsize);
	if (Utils::TryParseInt(fontsize, parsedValue))
	{
		wndMain.m_nFontSize = parsedValue;
	}
	else
	{
		wndMain.m_nFontSize = DEFAULT_FONT_SIZE;
	}

	// get font set
	std::string fontface;
	Utils::LoadResource("TYPEFACE", "INFORMATION", fontface);
	if (!fontface.empty())
	{
		// font typeface format: "Lucida Console" (example)
		wndMain.m_strFontName = fontface;
	}
	else
	{
		wndMain.m_strFontName = DEFAULT_FONT_NAME;
	}
	
	// get language id
	std::string language;
	Utils::LoadResource("LANGID", "INFORMATION", language);
	if (Utils::TryParseInt(language, parsedValue))
	{
		wndMain.SetLanguage(parsedValue);
	}
	else
	{
		wndMain.SetLanguage(0);
	}

	if (documentPath.empty())
	{
		std::string kdfMode;
		Utils::LoadResource("KDFMODE", "INFORMATION", kdfMode);
		wndMain.SetKdfMode(Utils::TryParseInt(kdfMode, parsedValue) ? parsedValue : static_cast<int>(AESLayer::KdfMode::Scrypt));
	}

	std::string themeMode;
	Utils::LoadResource("THEMEMODE", "INFORMATION", themeMode);
	if (Utils::TryParseInt(themeMode, parsedValue))
	{
		wndMain.SetThemeMode(parsedValue);
	}
	else
	{
		wndMain.SetThemeMode(static_cast<int>(ThemeMode::System));
	}

	wndMain.PrepareInitialWindowSizeForCreate();
	RECT initialWindowRect{ 0, 0, wndMain.m_nWindowSizeX, wndMain.m_nWindowSizeY };

	// create window
	if (wndMain.CreateEx(nullptr, &initialWindowRect) == nullptr)
	{
		ATLTRACE(_T("Main window creation failed!\n"));
		return 0;
	}
	wndMain.CheckFontSize();
	wndMain.CheckFontTypeFace();

	*fmSingleInstanceHWND = wndMain.m_hWnd;

	wndMain.ShowWindow(nCmdShow);

	int nRet = theLoop.Run();

	_Module.RemoveMessageLoop();
	ReleasePreviousImage(wndMain);

	return nRet;
}

int WINAPI _tWinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE, _In_ LPTSTR lpstrCmdLine, _In_ int nCmdShow)
{
	if (__argc == 4 && wcscmp(__wargv[1], L"--finish-save") == 0)
	{
		return FinishSave();
	}
	const HRESULT initialized = ::CoInitialize(nullptr);
	if (FAILED(initialized))
	{
		return 1;
	}
	AtlInitCommonControls(ICC_BAR_CLASSES);	// add flags to support other controls

	if (FAILED(_Module.Init(nullptr, hInstance)))
	{
		::CoUninitialize();
		return 1;
	}

	int nRet = Run(lpstrCmdLine, nCmdShow);

	_Module.Term();
	::CoUninitialize();

	return nRet;
}
