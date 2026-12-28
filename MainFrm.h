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

#pragma once

#include <string>
#include <sstream>
#include <iterator>
#include <list>
#include <iostream>
#include <algorithm>
#include <array>
#include <map>
#include <vector>
#include <cwctype>
#include <atldlgs.h>
//#include <windows.h>
#include "utils.h"
#include "DialogStyle.h"
#include "TextImport.h"
#include "LiveMarkdown.h"
#include "NoteNavigation.h"
#include "DraftWriter.h"

inline constexpr const char* DEFAULT_FONT_NAME = NAME_FONT_CONSOLAS;
constexpr unsigned int DEFAULT_FONT_SIZE = 12;
constexpr unsigned int DEFAULT_WIDTH = 650;
constexpr unsigned int DEFAULT_HEIGHT = 500;

#ifndef ECM_FIRST
#define ECM_FIRST 0x1500
#endif

#ifndef EM_SETCUEBANNER
#define EM_SETCUEBANNER (ECM_FIRST + 1)
#endif

enum class ThemeMode : int
{
	System = 0,
	Light = 1,
	Dark = 2
};

#include "CommandPalette.h"
#include "SettingsDlg.h"
#include "EditorTools.h"
#include "MarkdownCommands.h"

class CMainFrame 
	: public CFrameWindowImpl<CMainFrame>, public CMessageFilter, public CIdleHandler
{
public:
	DECLARE_FRAME_WND_CLASS(NULL, IDR_MAINFRAME)

	static DWORD GetWndStyle(DWORD dwStyle)
	{
		if (dwStyle == 0)
		{
			dwStyle = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
		}

		dwStyle |= WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
		dwStyle &= ~WS_CAPTION;
		return dwStyle;
	}

	static DWORD GetWndExStyle(DWORD dwExStyle)
	{
		return dwExStyle;
	}

	struct UndoBuffer
	{
		int m_nStartChar{};
		int m_nEndChar{};
		std::string m_strText;

		UndoBuffer() = default;
		UndoBuffer(const UndoBuffer&) = delete;
		UndoBuffer& operator=(const UndoBuffer&) = delete;
		~UndoBuffer() { CryptoPP::SecureWipeBuffer(m_strText.data(), m_strText.size()); }

		void Swap(UndoBuffer& other) noexcept
		{
			std::swap(m_nStartChar, other.m_nStartChar);
			std::swap(m_nEndChar, other.m_nEndChar);
			m_strText.swap(other.m_strText);
		}
	};

	// Both directions share one budget. Keep one step even for an oversized
	// document, preferring undo if there isn't room for both directions.
	static constexpr size_t kUndoByteBudget = 8 * 1024 * 1024;
	static constexpr size_t kUndoEntryLimit = 100;
	static constexpr UINT_PTR kUndoTimer = 0xE930;
	static constexpr UINT kTypingPauseMs = 500;
	using History = std::list<UndoBuffer>;
	History m_undo, m_redo;
	size_t m_historyBytes{};
	bool m_typing{};

	void TrimHistoryAfterAdding(size_t bytes)
	{
		m_historyBytes += bytes;
		while (m_undo.size() + m_redo.size() > 1 &&
			(m_historyBytes > kUndoByteBudget || m_undo.size() + m_redo.size() > kUndoEntryLimit))
		{
			auto& trim = m_redo.empty() ? m_undo : m_redo;
			m_historyBytes -= trim.front().m_strText.size();
			trim.pop_front();
		}
	}

	void FinishTyping()
	{
		m_view.GetSel(m_currentBuffer.m_nStartChar, m_currentBuffer.m_nEndChar);
		if (!m_typing) return;
		::KillTimer(m_hWnd, kUndoTimer);
		m_typing = false;
		m_currentBuffer.m_strText = GetText();
		if (!m_undo.empty() && m_undo.back().m_strText == m_currentBuffer.m_strText)
		{
			m_historyBytes -= m_undo.back().m_strText.size();
			m_undo.pop_back();
		}
		m_view.SetModify(m_currentBuffer.m_strText != m_text);
		if (m_isFindPanelVisible) UpdateFindPanelMatchStats(std::wstring::npos);
		UpdateStatusBar();
	}

	// EN_CHANGE arrives after RichEdit has replaced the selection. Capture it
	// before the first keystroke, without reading the whole document per key.
	void BeforeHistoryEdit(UINT message, WPARAM key)
	{
		if (m_ignoreEditNotifications || m_composing) return;
		if (message == WM_CUT || message == WM_PASTE || message == WM_CLEAR || message == EM_REPLACESEL ||
			message == WM_SETTEXT || (message == EM_SETSEL && (m_view.SendMessage(EM_GETEVENTMASK) & ENM_CHANGE)) ||
			message == WM_IME_STARTCOMPOSITION ||
			message == WM_LBUTTONDOWN || (message == WM_KEYDOWN && key >= VK_PRIOR && key <= VK_DOWN))
			FinishTyping();
		else if (!m_typing && (message == WM_CHAR || (message == WM_KEYDOWN && (key == VK_DELETE || key == VK_BACK))))
			m_view.GetSel(m_currentBuffer.m_nStartChar, m_currentBuffer.m_nEndChar);
	}

	CEdit m_view;
	LockNote::LiveMarkdown m_markdown;
	LockNote::EditorTools m_formatBar, m_editorMenu;
	bool m_showFormatBar{ true };
	WPARAM m_toolActivationKey{};
	int m_formatHeight{};
	static constexpr UINT_PTR kMarkdownTimer = 0xE931;
	bool m_markdownChanged{};
	bool m_composing{};
	CFont m_fontEdit;
	CFont m_fontUi;
	CFont m_fontToolbarIcons;
	CFont m_fontTitleBarIcons;
	CFont m_fontFindPanelText;
	CFont m_fontFindPanelIcons;
	std::string m_text;
	UndoBuffer m_currentBuffer{};
	std::string m_password;
	std::wstring m_modulePath;
	std::optional<Utils::FileVersion> m_moduleVersion;
	bool m_cleanTemplate{};
	std::wstring m_documentPath;
	std::string m_documentSnapshot;
	LockNote::DraftWriter m_draft;
	std::optional<std::string> m_restored;
	static constexpr UINT_PTR kDraftTimer = 0xE932;
	static constexpr UINT kDraftDelayMs = 2500;
	bool m_draftPending{};
	bool m_draftWarned{};
	bool m_passwordChanged{ false };
	bool m_kdfChanged{ false };

	DWORD m_dwSearchFlags = FR_DOWN;
	std::string m_strSearchString;

	int m_nWindowSizeX{ DEFAULT_WIDTH };
	int m_nWindowSizeY{ DEFAULT_HEIGHT };
	int m_nFontSize{ DEFAULT_FONT_SIZE };
	int m_nLanguage{ 0 };
	int m_nThemeMode{ static_cast<int>(ThemeMode::System) };
	std::map<WORD, std::wstring> m_languages{
		{ static_cast<WORD>(LANG_ENGLISH), L"en_US" },
		{ static_cast<WORD>(LANG_GERMAN), L"de_DE" },
		{ static_cast<WORD>(LANG_FRENCH), L"fr_FR" },
		{ static_cast<WORD>(LANG_SPANISH), L"es_ES" },
		{ static_cast<WORD>(LANG_PORTUGUESE), L"pt_PT" },
		{ static_cast<WORD>(LANG_ITALIAN), L"it_IT" },
		{ static_cast<WORD>(LANG_DUTCH), L"nl_NL" },
		{ static_cast<WORD>(LANG_SWEDISH), L"sv_SE" },
		{ static_cast<WORD>(LANG_POLISH), L"pl_PL" },
		{ static_cast<WORD>(LANG_RUSSIAN), L"ru_RU" }
	};

	std::string m_strFontName{ DEFAULT_FONT_NAME };
	AESLayer::KdfMode m_kdfMode{ AESLayer::KdfMode::Scrypt };
	bool m_bTraitsChanged{ false };
	bool m_ignoreEditNotifications{ false };
	bool m_isDarkThemeApplied{ false };
	bool m_isWordWrapEnabled{ true };
	static constexpr int kZoomStep = 10;
	int m_noteZoom{ 100 };
	int m_zoomWheelDelta{};
	int m_editorBaseMarginPx{ 20 };
	static constexpr int kStatusBarParts = 2;
	bool m_showEditorHint{ false };
	bool m_titleModified{ false };
	std::wstring m_editorHint;
	std::wstring m_statsFormat;
	static constexpr int kEditorBottomOverflowEpsilonPx = 1;
	static constexpr int kTopMenuOverflowMarker = -1;
	static constexpr UINT kTopMenuOverflowCommandBase = 0xE900;
	static constexpr UINT kFindPanelToggleButtonId = 0xE920;
	static constexpr UINT kFindPanelFindEditId = 0xE921;
	static constexpr UINT kFindPanelFindNextButtonId = 0xE922;
	static constexpr UINT kFindPanelFindPrevButtonId = 0xE923;
	static constexpr UINT kFindPanelOptionsButtonId = 0xE924;
	static constexpr UINT kFindPanelCloseButtonId = 0xE925;
	static constexpr UINT kFindPanelReplaceEditId = 0xE926;
	static constexpr UINT kFindPanelReplaceButtonId = 0xE927;
	static constexpr UINT kFindPanelReplaceAllButtonId = 0xE928;
	static constexpr UINT kFindPanelOptionMatchCaseId = 0xE929;
	static constexpr UINT kFindPanelOptionWrapId = 0xE92A;
	static constexpr UINT kFindPanelOptionMatchCaseButtonId = 0xE92B;
	static constexpr UINT kFindPanelOptionWrapButtonId = 0xE92C;
	static constexpr int kMinimumWindowTrackWidth = 680;
	static constexpr int kMinimumWindowTrackHeight = 440;
	static constexpr int kStoredWindowMinWidth = 320;
	static constexpr int kStoredWindowMinHeight = 240;
	static constexpr int kTitleBarButtonMinimize = 0;
	static constexpr int kTitleBarButtonMaximize = 1;
	static constexpr int kTitleBarButtonClose = 2;
	static constexpr int kTitleBarButtonCount = 3;
	COLORREF m_viewTextColor{ ::GetSysColor(COLOR_WINDOWTEXT) };
	COLORREF m_viewBackgroundColor{ ::GetSysColor(COLOR_WINDOW) };
	COLORREF m_frameBackgroundColor{ ::GetSysColor(COLOR_3DFACE) };
	COLORREF m_titleBarBackgroundColor{ RGB(24, 24, 24) };
	COLORREF m_topBarBackgroundColor{ RGB(32, 32, 32) };
	COLORREF m_topBarTextColor{ RGB(232, 232, 232) };
	COLORREF m_topBarHoverColor{ RGB(57, 57, 57) };
	COLORREF m_topBarPressedColor{ RGB(72, 72, 72) };
	COLORREF m_topBarDividerColor{ RGB(62, 62, 62) };
	COLORREF m_statusBarBackgroundColor{ RGB(32, 32, 32) };
	COLORREF m_statusBarDividerColor{ RGB(62, 62, 62) };
	COLORREF m_statusBarTextColor{ RGB(222, 222, 222) };
	COLORREF m_findPanelBackgroundColor{ RGB(40, 40, 40) };
	COLORREF m_findPanelBorderColor{ RGB(84, 84, 84) };
	COLORREF m_findPanelButtonHoverColor{ RGB(60, 60, 60) };
	COLORREF m_findPanelButtonPressedColor{ RGB(72, 72, 72) };
	COLORREF m_findPanelButtonTextColor{ RGB(230, 230, 230) };
	COLORREF m_findPanelInputBackgroundColor{ RGB(30, 30, 30) };
	COLORREF m_findPanelInputBorderColor{ RGB(98, 98, 98) };
	COLORREF m_findPanelAccentColor{ RGB(0, 120, 215) };
	COLORREF m_findPanelPopupBackgroundColor{ RGB(44, 44, 46) };
	COLORREF m_findPanelPopupBorderColor{ RGB(84, 84, 84) };
	COLORREF m_findPanelPopupHoverColor{ RGB(60, 60, 60) };
	CBrush m_viewBackgroundBrush;
	CBrush m_frameBackgroundBrush;
	CBrush m_statusBarBackgroundBrush;
	CBrush m_findPanelInputBrush;
	HMENU m_hMainMenu{ nullptr };
	int m_nTopBarHeight{ 50 };
	int m_nTopTitleBarHeight{ 50 };
	int m_nTopMenuHeight{ 50 };
	std::vector<int> m_topMenuPopupPositions;
	std::vector<RECT> m_topMenuButtonRects;
	std::vector<std::wstring> m_topMenuCaptions;
	std::vector<int> m_topMenuOverflowPopupPositions;
	std::vector<std::wstring> m_topMenuOverflowCaptions;
	RECT m_topBarIconRect{};
	RECT m_topBarTitleRect{};
	std::array<RECT, kTitleBarButtonCount> m_titleBarButtonRects{};
	std::wstring m_topBarTitleText;
	std::wstring m_displayTitle;
	int m_titleBarHoveredButtonIndex{ -1 };
	int m_titleBarPressedButtonIndex{ -1 };
	int m_topMenuHoveredIndex{ -1 };
	int m_topMenuPressedIndex{ -1 };

	bool m_hasPreparedInitialWindowSize{ false };
	bool m_hasLoadedPersistedWindowSize{ false };
	UINT m_lastSizeMessageType{ SIZE_RESTORED };
	std::array<std::wstring, kStatusBarParts> m_statusBarPartTexts;
	HWND m_hFindPanelToggleButton{ nullptr };
	HWND m_hFindPanelBackgroundHost{ nullptr };
	HWND m_hFindPanelFindEdit{ nullptr };
	HWND m_hFindPanelFindNextButton{ nullptr };
	HWND m_hFindPanelFindPrevButton{ nullptr };
	HWND m_hFindPanelOptionsButton{ nullptr };
	HWND m_hFindPanelCloseButton{ nullptr };
	HWND m_hFindPanelReplaceEdit{ nullptr };
	HWND m_hFindPanelReplaceButton{ nullptr };
	HWND m_hFindPanelReplaceAllButton{ nullptr };
	HWND m_hFindPanelStatusLabel{ nullptr };
	HWND m_hFindPanelOptionsPopup{ nullptr };
	HWND m_hFindPanelOptionMatchCaseButton{ nullptr };
	HWND m_hFindPanelOptionWrapButton{ nullptr };
	HWND m_hFindPanelTooltip{ nullptr };
	std::map<HWND, std::wstring> m_findPanelTooltipTexts;
	bool m_isFindPanelVisible{ false };
	bool m_isReplacePanelVisible{ false };
	bool m_isFindWrapEnabled{ true };
	bool m_isFindPanelOptionsPopupVisible{ false };
	bool m_isMenuPopupTracking{ false };
	HWND m_hHotFindPanelButton{ nullptr };
	bool m_findKeyboardFocus{};
	RECT m_findPanelRect{};
	RECT m_findPanelFindEditFrameRect{};
	RECT m_findPanelReplaceEditFrameRect{};
	RECT m_findPanelOptionsPopupRect{};
	size_t m_findPanelMatchIndex{ 0 };
	size_t m_findPanelMatchCount{ 0 };

	CMainFrame()
	{
	}

	virtual ~CMainFrame()
	{
		CryptoPP::SecureWipeBuffer(m_password.data(), m_password.size());
		CryptoPP::SecureWipeBuffer(m_text.data(), m_text.size());
		if (m_restored) CryptoPP::SecureWipeBuffer(m_restored->data(), m_restored->size());
	}

	virtual BOOL PreTranslateMessage(MSG* pMsg)
	{
		if (!pMsg) return FALSE;
		// A command returns focus to RichEdit before the user releases the key.
		if (m_toolActivationKey && pMsg->wParam == m_toolActivationKey)
		{
			if (pMsg->message == WM_KEYDOWN && (pMsg->lParam & (1L << 30))) return TRUE;
			if (pMsg->message == WM_KEYUP || pMsg->message == WM_KEYDOWN) m_toolActivationKey = 0;
		}
		if (m_editorMenu.Filter(*pMsg) || m_formatBar.Filter(*pMsg))
		{
			if (pMsg->message == WM_KEYDOWN && (pMsg->wParam == VK_RETURN || pMsg->wParam == VK_SPACE))
				m_toolActivationKey = pMsg->wParam;
			return TRUE;
		}
		if (m_isFindPanelOptionsPopupVisible)
		{
			switch (pMsg->message)
			{
			case WM_LBUTTONDOWN:
			case WM_RBUTTONDOWN:
			case WM_MBUTTONDOWN:
			case WM_NCLBUTTONDOWN:
			case WM_NCRBUTTONDOWN:
			case WM_NCMBUTTONDOWN:
			{
				POINT ptScreen{
					GET_X_LPARAM(pMsg->lParam),
					GET_Y_LPARAM(pMsg->lParam)
				};
				const bool isClientMouseMessage =
					pMsg->message == WM_LBUTTONDOWN ||
					pMsg->message == WM_RBUTTONDOWN ||
					pMsg->message == WM_MBUTTONDOWN;
				if (isClientMouseMessage && pMsg->hwnd != nullptr && ::IsWindow(pMsg->hwnd))
				{
					::ClientToScreen(pMsg->hwnd, &ptScreen);
				}

				const bool isInsidePopup =
					IsScreenPointInWindow(m_hFindPanelOptionsPopup, ptScreen) ||
					IsScreenPointInWindow(m_hFindPanelOptionMatchCaseButton, ptScreen) ||
					IsScreenPointInWindow(m_hFindPanelOptionWrapButton, ptScreen);
				const bool isInsideOptionsButton = IsScreenPointInWindow(m_hFindPanelOptionsButton, ptScreen);
				if (!isInsidePopup && !isInsideOptionsButton)
				{
					SetFindPanelOptionsPopupVisible(false);
				}
				break;
			}
			default:
				break;
			}
		}

		if (pMsg->message == WM_KEYDOWN)
		{
			const bool ctrlPressed = (::GetKeyState(VK_CONTROL) & 0x8000) != 0;
			const bool shiftPressed = (::GetKeyState(VK_SHIFT) & 0x8000) != 0;
			if (ctrlPressed && shiftPressed && pMsg->wParam == 'P')
			{
				ShowCommandPalette();
				return TRUE;
			}

			const HWND hFocus = ::GetFocus();
			if (hFocus == m_view.m_hWnd && !ctrlPressed && !m_composing && !(::GetKeyState(VK_MENU) & 0x8000))
			{
				if (pMsg->wParam == VK_F6 && m_formatBar.Open())
				{
					m_formatBar.FocusFirst();
					return TRUE;
				}
				if ((pMsg->wParam == VK_TAB || (pMsg->wParam == VK_RETURN && !shiftPressed)) &&
					EditMarkdown(static_cast<int>(pMsg->wParam), shiftPressed)) return TRUE;
				if (pMsg->wParam == VK_TAB && shiftPressed) return TRUE;
				if ((pMsg->wParam == VK_F10 && shiftPressed) || pMsg->wParam == VK_APPS)
				{
					EditorContext(-1);
					return TRUE;
				}
			}
			if (m_isFindPanelVisible && hFocus && IsFindPanelControl(hFocus) && !ctrlPressed)
			{
				const bool popup = m_isFindPanelOptionsPopupVisible;
				const auto key = pMsg->wParam;
				// Holding Enter may advance Find, but must never repeat an edit or
				// activate a newly focused option after opening the popup.
				if (key == VK_RETURN && (pMsg->lParam & (1L << 30)) && hFocus != m_hFindPanelFindEdit)
					return TRUE;
				if (key == VK_TAB || (popup && (key == VK_DOWN || key == VK_UP)))
				{
					const HWND group = popup ? m_hFindPanelOptionsPopup : m_hFindPanelBackgroundHost;
					const HWND current = ::IsChild(group, hFocus) ? hFocus : nullptr;
					const bool backwards = key == VK_UP || (key == VK_TAB && shiftPressed);
					if (const HWND next = ::GetNextDlgTabItem(group, current, backwards))
					{
						m_findKeyboardFocus = true;
						::SetFocus(next);
						if (next == m_hFindPanelFindEdit || next == m_hFindPanelReplaceEdit)
							::SendMessageW(next, EM_SETSEL, 0, -1);
					}
					return TRUE;
				}
				if ((key == VK_SPACE || key == VK_RETURN) &&
					hFocus != m_hFindPanelFindEdit && hFocus != m_hFindPanelReplaceEdit)
				{
					m_findKeyboardFocus = true;
					if (key == VK_RETURN)
					{
						::SendMessageW(::GetParent(hFocus), WM_COMMAND,
							MAKEWPARAM(::GetDlgCtrlID(hFocus), BN_CLICKED), reinterpret_cast<LPARAM>(hFocus));
						return TRUE;
					}
				}
			}
			if (hFocus == m_hFindPanelFindEdit && pMsg->wParam == VK_RETURN)
			{
				if (shiftPressed) m_dwSearchFlags &= ~FR_DOWN;
				else m_dwSearchFlags |= FR_DOWN;
				FindNext();
				return TRUE;
			}
			if (hFocus == m_hFindPanelReplaceEdit && pMsg->wParam == VK_RETURN)
			{
				ReplaceCurrentSelection();
				return TRUE;
			}
			if (m_isFindPanelOptionsPopupVisible && pMsg->wParam == VK_ESCAPE)
			{
				SetFindPanelOptionsPopupVisible(false);
				FocusFindPanelEdit(false);
				return TRUE;
			}
			if (m_isFindPanelVisible && pMsg->wParam == VK_ESCAPE)
			{
				SetFindPanelVisible(false);
				m_view.SetFocus();
				return TRUE;
			}
		}

		if (CFrameWindowImpl<CMainFrame>::PreTranslateMessage(pMsg))
		{
			return TRUE;
		}

		return FALSE;
	}

	virtual BOOL OnIdle()
	{
		return FALSE;
	}

	BEGIN_MSG_MAP(CMainFrame)
		MESSAGE_HANDLER(WM_CREATE, OnCreate)
		MESSAGE_HANDLER(WM_ACTIVATE, OnActivate)
		MESSAGE_HANDLER(WM_ACTIVATEAPP, OnActivateApp)
		MESSAGE_HANDLER(WM_MOVE, OnMove)
		MESSAGE_HANDLER(WM_SIZE, OnSize)
		MESSAGE_HANDLER(WM_DPICHANGED, OnDpiChanged)
		MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
		MESSAGE_HANDLER(WM_CLOSE, OnClose)
		MESSAGE_HANDLER(WM_SETTINGCHANGE, OnSettingChange)
		MESSAGE_HANDLER(WM_GETMINMAXINFO, OnGetMinMaxInfo)
		MESSAGE_HANDLER(WM_NCCALCSIZE, OnNcCalcSize)
		MESSAGE_HANDLER(WM_NCHITTEST, OnNcHitTest)
		MESSAGE_HANDLER(WM_NCACTIVATE, OnNcActivate)
		MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnCtlColorEdit)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnCtlColorStatic)
		MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
		MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBkgnd)
		MESSAGE_HANDLER(WM_PAINT, OnPaint)
		MESSAGE_HANDLER(WM_CONTEXTMENU, OnContextMenu)
		MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
		MESSAGE_HANDLER(WM_MOUSELEAVE, OnMouseLeave)
		MESSAGE_HANDLER(WM_TIMER, OnTimer)
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnLButtonDown)
		MESSAGE_HANDLER(WM_LBUTTONDBLCLK, OnLButtonDblClk)
		MESSAGE_HANDLER(WM_LBUTTONUP, OnLButtonUp)
		MESSAGE_HANDLER(WM_RBUTTONUP, OnRButtonUp)
		MESSAGE_HANDLER(WM_NCRBUTTONUP, OnNcRButtonUp)
		MESSAGE_HANDLER(WM_CANCELMODE, OnCancelMode)
		MESSAGE_HANDLER(WM_CAPTURECHANGED, OnCaptureChanged)
		MESSAGE_HANDLER(WM_ENTERMENULOOP, OnEnterMenuLoop)
		MESSAGE_HANDLER(WM_EXITMENULOOP, OnExitMenuLoop)
		MESSAGE_HANDLER(WM_MENUSELECT, OnMenuSelect)
		MESSAGE_HANDLER(WM_DROPFILES, OnDropFiles)
		COMMAND_ID_HANDLER(ID_APP_EXIT, OnFileExit)
		COMMAND_ID_HANDLER(ID_FILE_OPEN, OnFileOpen)
		COMMAND_ID_HANDLER(ID_FILE_UPGRADE, OnFileUpgrade)
		COMMAND_ID_HANDLER(ID_FILE_SAVE, OnFileSave)
		COMMAND_ID_HANDLER(ID_FILE_CHANGEPASSWORD, OnFileChangePassword)
		COMMAND_ID_HANDLER(ID_FILE_SAVE_AS, OnFileSaveAs)
		COMMAND_ID_HANDLER(ID_APP_ABOUT, OnAppAbout)
		COMMAND_ID_HANDLER(ID_EDIT_SELECT_ALL, OnEditSelectAll)
		COMMAND_ID_HANDLER(ID_EDIT_COPY, OnEditCopy)
		COMMAND_ID_HANDLER(ID_EDIT_CUT, OnEditCut)
		COMMAND_ID_HANDLER(ID_EDIT_PASTE, OnEditPaste)
		COMMAND_ID_HANDLER(ID_EDIT_UNDO, OnEditUndo)
		COMMAND_ID_HANDLER(ID_NOTE_REDO, OnEditRedo)
		COMMAND_ID_HANDLER(ID_NOTE_GOTO, OnNoteGoTo)
		COMMAND_ID_HANDLER(ID_NOTE_DATE, OnNoteDate)
		COMMAND_ID_HANDLER(ID_NOTE_WRAP, OnNoteWrap)
		COMMAND_ID_HANDLER(ID_NOTE_ZOOM_IN, OnNoteZoom)
		COMMAND_ID_HANDLER(ID_NOTE_ZOOM_OUT, OnNoteZoom)
		COMMAND_ID_HANDLER(ID_NOTE_ZOOM_RESET, OnNoteZoom)
		COMMAND_ID_HANDLER(ID_EDIT_FIND, OnEditFind)
		COMMAND_ID_HANDLER(ID_EDIT_FINDNEXT, OnEditFindNext)
		COMMAND_ID_HANDLER(ID_EDIT_FINDPREVIOUS, OnEditFindPrevious)
		COMMAND_ID_HANDLER(ID_EDIT_REPLACE_PANEL, OnEditReplace)
		COMMAND_ID_HANDLER(ID_VIEW_FONTSIZE_9, OnViewFontSize)
		COMMAND_ID_HANDLER(ID_VIEW_FONTSIZE_10, OnViewFontSize)
		COMMAND_ID_HANDLER(ID_VIEW_FONTSIZE_12, OnViewFontSize)
		COMMAND_ID_HANDLER(ID_VIEW_FONTSIZE_14, OnViewFontSize)
		COMMAND_ID_HANDLER(ID_FONT_ARIAL, OnViewFontTypeFace)
		COMMAND_ID_HANDLER(ID_FONT_COURIER_NEW, OnViewFontTypeFace)
		COMMAND_ID_HANDLER(ID_FONT_LUCIDA_CONSOLE, OnViewFontTypeFace)
		COMMAND_ID_HANDLER(ID_FONT_TAHOMA, OnViewFontTypeFace)
		COMMAND_ID_HANDLER(ID_FONT_VERDANA, OnViewFontTypeFace)
		COMMAND_ID_HANDLER(ID_FONT_CONSOLAS, OnViewFontTypeFace)
		COMMAND_ID_HANDLER(ID_FONT_CASCADIA_CODE, OnViewFontTypeFace)
		COMMAND_ID_HANDLER(ID_CHANGE_LANGUAGE, OnChangeLanguage)
		COMMAND_ID_HANDLER(LANG_ENGLISH, OnChangeLanguage)
		COMMAND_ID_HANDLER(LANG_GERMAN, OnChangeLanguage)
		COMMAND_ID_HANDLER(LANG_FRENCH, OnChangeLanguage)
		COMMAND_ID_HANDLER(LANG_SPANISH, OnChangeLanguage)
		COMMAND_ID_HANDLER(LANG_ITALIAN, OnChangeLanguage)
		COMMAND_ID_HANDLER(LANG_PORTUGUESE, OnChangeLanguage)
		COMMAND_ID_HANDLER(LANG_DUTCH, OnChangeLanguage)
		COMMAND_ID_HANDLER(LANG_SWEDISH, OnChangeLanguage)
		COMMAND_ID_HANDLER(LANG_POLISH, OnChangeLanguage)
		COMMAND_ID_HANDLER(LANG_RUSSIAN, OnChangeLanguage)
		COMMAND_ID_HANDLER(ID_ENCRYPTION_SCRYPT, OnSetEncryptionMode)
		COMMAND_ID_HANDLER(ID_ENCRYPTION_PBKDF2, OnSetEncryptionMode)
		NOTIFY_HANDLER(IDC_NOTE_EDITOR, EN_SELCHANGE, OnEditorSelection)
		COMMAND_ID_HANDLER(ID_MARKDOWN_BOLD, OnMarkdownEmphasis)
		COMMAND_ID_HANDLER(ID_MARKDOWN_ITALIC, OnMarkdownEmphasis)
		COMMAND_ID_HANDLER(ID_MARKDOWN_STRIKE, OnMarkdownEmphasis)
		COMMAND_ID_HANDLER(ID_NOTE_SETTINGS, OnNoteSettings)
		COMMAND_RANGE_HANDLER(ID_MD_BAR, ID_MD_GRID_LAST, OnEditorCommand)
		COMMAND_ID_HANDLER(ID_VIEW_COMMAND_PALETTE, OnViewCommandPalette)
		COMMAND_ID_HANDLER(ID_THEME_SYSTEM, OnChangeTheme)
		COMMAND_ID_HANDLER(ID_THEME_LIGHT, OnChangeTheme)
		COMMAND_ID_HANDLER(ID_THEME_DARK, OnChangeTheme)
		COMMAND_ID_HANDLER(kFindPanelToggleButtonId, OnFindPanelToggleReplace)
		COMMAND_ID_HANDLER(kFindPanelFindNextButtonId, OnFindPanelFindNext)
		COMMAND_ID_HANDLER(kFindPanelFindPrevButtonId, OnFindPanelFindPrev)
		COMMAND_ID_HANDLER(kFindPanelOptionsButtonId, OnFindPanelOptions)
		COMMAND_ID_HANDLER(kFindPanelCloseButtonId, OnFindPanelClose)
		COMMAND_ID_HANDLER(kFindPanelReplaceButtonId, OnFindPanelReplaceOne)
		COMMAND_ID_HANDLER(kFindPanelReplaceAllButtonId, OnFindPanelReplaceAll)
		COMMAND_ID_HANDLER(kFindPanelOptionMatchCaseButtonId, OnFindPanelToggleMatchCase)
		COMMAND_ID_HANDLER(kFindPanelOptionWrapButtonId, OnFindPanelToggleWrap)
		COMMAND_HANDLER(kFindPanelFindEditId, EN_CHANGE, OnFindPanelFindTextChange)
		COMMAND_HANDLER(kFindPanelFindEditId, EN_SETFOCUS, OnFindPanelEditFocusChange)
		COMMAND_HANDLER(kFindPanelFindEditId, EN_KILLFOCUS, OnFindPanelEditFocusChange)
		COMMAND_HANDLER(kFindPanelReplaceEditId, EN_SETFOCUS, OnFindPanelEditFocusChange)
		COMMAND_HANDLER(kFindPanelReplaceEditId, EN_KILLFOCUS, OnFindPanelEditFocusChange)
		COMMAND_CODE_HANDLER(EN_CHANGE, OnChange)
		CHAIN_MSG_MAP(CFrameWindowImpl<CMainFrame>)
	END_MSG_MAP()

	void RefreshMarkdown(bool full)
	{
		::KillTimer(m_hWnd, kMarkdownTimer);
		m_markdownChanged |= full;
		if (m_composing) return;
		m_markdown.update(m_view, m_fontEdit, m_nFontSize, m_viewTextColor, m_viewBackgroundColor,
			m_findPanelAccentColor, m_isDarkThemeApplied, m_markdownChanged, full, m_isWordWrapEnabled);
		m_markdownChanged = false;
		// RichEdit can restore its horizontal bar after reformatting a wide paragraph.
		if (m_isWordWrapEnabled && (m_view.GetStyle() & WS_HSCROLL))
			::SendMessageW(m_view, EM_SHOWSCROLLBAR, SB_HORZ, FALSE);
		// A synchronous refresh can consume the pending selection timer.
		UpdateStatusBar();
	}

	LRESULT OnEditorSelection(int, LPNMHDR, BOOL&)
	{
		if (!m_ignoreEditNotifications && !m_markdownChanged && !m_composing)
			::SetTimer(m_hWnd, kMarkdownTimer, 16, nullptr);
		return 0;
	}

	bool CanFormatMarkdown() const
	{
		return m_view.m_hWnd && ::GetFocus() == m_view.m_hWnd;
	}

	LRESULT OnNoteGoTo(WORD, WORD, HWND, BOOL&)
	{
		if (!m_view.m_hWnd || m_composing) return 0;
		int first{}, last{};
		m_view.GetSel(first, last);
		LockNote::NotePosition position;
		if (!LockNote::GetNotePosition(m_view, first, position))
		{
			::MessageBeep(MB_ICONWARNING);
			return 0;
		}
		LockNote::GoToLineDialog dialog(position, m_isDarkThemeApplied);
		if (dialog.DoModal(m_hWnd) != IDOK) return 0;

		long offset{};
		if (dialog.Line() > 1)
		{
			auto range = LockNote::NoteRange(m_view, 0);
			if (!range || range->SetIndex(tomParagraph, dialog.Line(), tomMove) != S_OK ||
				FAILED(range->GetStart(&offset)))
			{
				::MessageBeep(MB_ICONWARNING);
				return 0;
			}
		}
		m_view.SetFocus();
		m_view.SetSel(offset, offset, TRUE);
		RefreshMarkdown(false);
		m_view.SendMessage(EM_SCROLLCARET);
		return 0;
	}

	LRESULT OnNoteDate(WORD, WORD, HWND, BOOL&)
	{
		if (!CanFormatMarkdown() || m_composing) return 0;
		const auto stamp = LockNote::LocalTimestamp();
		if (stamp.empty()) return 0;
		FinishTyping();
		int first{}, last{};
		m_view.GetSel(first, last);
		const int length = LockNote::EditorLength(m_view);
		if (first < 0 || last < first || last > length) return 0;
		const auto limit = LockNote::Core::CryptoService::MaxSupportedPlaintextBytes();
		bool fits = length - (last - first) + stamp.size() <= m_view.GetLimitText();
		// Near the byte limit, account for the selected text and original line endings.
		if (fits && m_currentBuffer.m_strText.size() + wstring_to_utf8(stamp).size() > limit)
		{
			const size_t size = length - (last - first) + stamp.size();
			CryptoPP::SecBlock<wchar_t> text((std::max)(size, static_cast<size_t>(length)) + 1);
			TEXTRANGEW all{ { 0, length }, text.data() };
			if (::SendMessageW(m_view, EM_GETTEXTRANGE, 0, reinterpret_cast<LPARAM>(&all)) != length) return 0;
			std::char_traits<wchar_t>::move(text.data() + first + stamp.size(), text.data() + last, length - last);
			std::copy(stamp.begin(), stamp.end(), text.data() + first);
			fits = LockNote::Text::LineEndings(m_text).fits({ text.data(), size }, limit);
		}
		if (!fits)
		{
			::MessageBeep(MB_ICONWARNING);
			return 0;
		}
		m_view.ReplaceSel(stamp.c_str(), TRUE);
		FinishTyping();
		m_view.SendMessage(EM_SCROLLCARET);
		return 0;
	}

	void ShowEditorMenu(int kind, RECT anchor, bool keyboard, bool nested = false)
	{
		if (!m_view.m_hWnd || m_composing) return;
		m_view.SetFocus();
		FinishTyping();
		int first{}, last{};
		m_view.GetSel(first, last);
		const auto length = LockNote::EditorLength(m_view);
		LockNote::EditorTools::State state{ CanUndoNote(), CanRedoNote(), first != last, length > 0,
			::IsClipboardFormatAvailable(CF_UNICODETEXT) != FALSE };
		if ((!kind || kind == ID_MD_TABLE || kind == ID_MD_LISTS) && length > 0 && static_cast<size_t>(length) <= LockNote::Markdown::MaxChars)
		{
			auto source = LockNote::EditorText(m_view);
			last = (std::min)(last, static_cast<int>(source.size()));
			if (kind == ID_MD_LISTS)
			{
				using A = LockNote::MarkdownEditing::Action;
				const auto status = LockNote::MarkdownEditing::InspectLists(source, first, last);
				state.indent = status.indent;
				state.outdent = status.outdent;
				state.currentList = status.kind == A::Bullet ? ID_MD_BULLET :
					status.kind == A::Number ? ID_MD_NUMBER : status.kind == A::Task ? ID_MD_TASK : 0;
			}
			else if (auto cell = LockNote::MarkdownTable::Locate(source, first, last))
			{
				state.rows = cell->rows;
				state.columns = cell->columns;
			}
			CryptoPP::SecureWipeBuffer(source.data(), source.size());
		}
		m_editorMenu.Popup(kind, anchor, state, keyboard, nested);
	}

	void EditorContext(LPARAM point)
	{
		const bool keyboard = point == -1;
		POINT pt{ GET_X_LPARAM(point), GET_Y_LPARAM(point) };
		if (keyboard)
		{
			::GetCaretPos(&pt);
			pt.y += m_editorBaseMarginPx;
			::ClientToScreen(m_view, &pt);
		}
		else
		{
			POINT where = pt;
			::ScreenToClient(m_view, &where);
			const auto at = m_view.SendMessage(EM_CHARFROMPOS, 0, reinterpret_cast<LPARAM>(&where));
			int a{}, b{};
			m_view.GetSel(a, b);
			if (at >= 0 && (at < a || at > b || a == b))
				m_view.SetSel(static_cast<int>(at), static_cast<int>(at));
		}
		ShowEditorMenu(0, {pt.x, pt.y, pt.x, pt.y}, keyboard);
	}

	bool EditMarkdown(int id, bool backwards = false)
	{
		using namespace LockNote;
		if (!CanFormatMarkdown() || m_composing || m_ignoreEditNotifications ||
			static_cast<size_t>(EditorLength(m_view)) > Markdown::MaxChars) return false;
		int first{}, last{};
		m_view.GetSel(first, last);
		auto source = EditorText(m_view);
		// RichEdit includes a virtual final paragraph when selecting all.
		last = (std::min)(last, static_cast<int>(source.size()));
		auto patch = GetMarkdownPatch(source, first, last, id, backwards);
		CryptoPP::SecureWipeBuffer(source.data(), source.size());
		if (!patch) return false;

		FinishTyping();
		auto& p = *patch;
		const size_t length = source.size() - (p.end - p.start) + p.text.size();
		if (length > Markdown::MaxChars || p.selectionStart < 0 || p.selectionEnd < p.selectionStart ||
			static_cast<size_t>(p.selectionEnd) > length)
		{
			CryptoPP::SecureWipeBuffer(p.text.data(), p.text.size());
			::MessageBeep(MB_ICONWARNING);
			return true;
		}
		ApplyEditorEdit(p.start, p.end, p.text, {p.selectionStart, p.selectionEnd}, length);
		CryptoPP::SecureWipeBuffer(p.text.data(), p.text.size());
		return true;
	}

	void ApplyEditorEdit(long first, long last, std::wstring_view text, CHARRANGE selection, size_t length)
	{
		const bool changed = first != last || !text.empty();
		// Make one undo entry, retaining the original caret rather than the replaced range.
		m_ignoreEditNotifications = true;
		bool success = true;
		if (changed)
		{
			m_view.SetSel(first, last, TRUE);
			success = LockNote::LoadEditorText(m_view, text, true) && static_cast<size_t>(LockNote::EditorLength(m_view)) == length;
		}
		if (success) m_view.SetSel(selection.cpMin, selection.cpMax, TRUE);
		m_ignoreEditNotifications = false;
		if (!success)
		{
			SetViewTextWithoutTracking(m_currentBuffer.m_strText, &m_currentBuffer);
			m_view.SetModify(m_currentBuffer.m_strText != m_text);
			::MessageBeep(MB_ICONWARNING);
			return;
		}
		if (changed)
		{
			BOOL handled{};
			OnChange(0, 0, m_view, handled);
			FinishTyping();
		}
		RefreshMarkdown(false);
		m_view.SendMessage(EM_SCROLLCARET);
	}

	LRESULT OnEditorCommand(WORD source, WORD id, HWND origin, BOOL&)
	{
		if (m_composing) return 0;
		if (id == ID_MD_BAR)
		{
			m_showFormatBar = !m_showFormatBar;
			m_bTraitsChanged = true;
			LayoutMainControls();
			return 0;
		}
		if (id == ID_MD_HEADINGS || id == ID_MD_LISTS || id == ID_MD_TABLE)
		{
			RECT anchor{};
			HWND button = origin ? origin : m_formatBar.Open() ? m_formatBar.GetDlgItem(id).m_hWnd : nullptr;
			if (!button || !::GetWindowRect(button, &anchor))
			{
				::GetWindowRect(m_view, &anchor);
				anchor.bottom = anchor.top;
			}
			ShowEditorMenu(id, anchor, !origin || source == 1, m_editorMenu.Contains(origin));
			return 0;
		}
		m_view.SetFocus();
		if (id == ID_MD_DELETE) m_view.SendMessage(WM_CLEAR);
		else if (!EditMarkdown(id)) ::MessageBeep(MB_ICONWARNING);
		return 0;
	}

	LRESULT OnNoteSettings(WORD, WORD, HWND, BOOL&)
	{
		FinishTyping();
		CSettingsDlg dlg({ ParseThemeMode(m_nThemeMode), m_strFontName, m_nFontSize, IsWordWrapEnabled(), m_showFormatBar },
			m_isDarkThemeApplied, IsSystemDarkThemeEnabled());
		if (dlg.DoModal(m_hWnd) == IDOK)
		{
			const auto& s = dlg.Value();
			if (s.theme != ParseThemeMode(m_nThemeMode) || s.font != m_strFontName ||
				s.size != m_nFontSize || s.wrap != IsWordWrapEnabled() || s.toolbar != m_showFormatBar)
			{
				m_bTraitsChanged = true;
				m_nThemeMode = static_cast<int>(s.theme);
				m_strFontName = s.font;
				m_nFontSize = s.size;
				m_showFormatBar = s.toolbar;
				SetWordWrapEnabled(s.wrap);
				RebuildEditorFont(static_cast<int>(GetWindowDpiValue(m_hWnd)));
				CheckFontSize();
				CheckFontTypeFace();
				UpdateThemeMenuChecks();
				ApplyTheme();
				LayoutMainControls();
			}
		}
		m_view.SetFocus();
		return 0;
	}

	LRESULT OnMarkdownEmphasis(WORD, WORD command, HWND, BOOL&)
	{
		if (!CanFormatMarkdown()) return 0;

		int first = 0, last = 0;
		m_view.GetSel(first, last);
		const wchar_t marker = command == ID_MARKDOWN_STRIKE ? L'~' : L'*';
		const int width = command == ID_MARKDOWN_ITALIC ? 1 : 2;
		// A range starting after blank paragraphs can shift in RichEdit. Read from offset zero. EDIT offsets are UTF-16 code units.
		const int length = LockNote::EditorLength(m_view);
		last = (std::min)(last, length);
		if (first < 0 || last < first) return 0;
		const int end = last + (std::min)(length - last, 3);
		// Leave room on both sides to wrap the selection in this same wiped buffer.
		CryptoPP::SecBlock<wchar_t> buffer(static_cast<size_t>(end) + 2 * width + 1);
		auto* text = buffer.data() + width;
		TEXTRANGEW prefix{ {0, end}, text };
		text[end] = L'\0';
		if ((end && ::SendMessageW(m_view, EM_GETTEXTRANGE, 0, reinterpret_cast<LPARAM>(&prefix)) != end) ||
			IS_LOW_SURROGATE(text[first]) || IS_LOW_SURROGATE(text[last])) return 0;

		int pairs = 0;
		while (pairs < 3 && first > pairs && last + pairs < end &&
			text[first - pairs - 1] == marker && text[last + pairs] == marker)
		{
			++pairs;
		}
		// A triple run combines bold and italic. A double run is bold only.
		const bool remove = pairs == width || pairs == 3;
		FinishTyping();
		const size_t growth = remove ? 0 : 2 * width;
		if (growth && (length + growth > m_view.GetLimitText() ||
			m_currentBuffer.m_strText.size() + growth > LockNote::Core::CryptoService::MaxSupportedPlaintextBytes()))
		{
			::MessageBeep(MB_ICONWARNING);
			return 0;
		}

		const int padding = remove ? 0 : width;
		auto* replacement = text + first - padding;
		std::fill_n(replacement, padding, marker);
		std::fill_n(text + last, padding, marker);
		text[last + padding] = L'\0';

		const int shift = remove ? -width : width;
		const int margin = remove ? width : 0;
		ApplyEditorEdit(first - margin, last + margin, {replacement, static_cast<size_t>(last - first + 2 * padding)},
			{first + shift, last + shift}, static_cast<size_t>(length + 2 * shift));
		return 0;
	}

	std::string GetText() const
	{
		auto source = LockNote::EditorText(m_view, true);
		auto result = wstring_to_utf8(source);
		LockNote::Text::LineEndings(m_text).restore(result);
		CryptoPP::SecureWipeBuffer(source.data(), source.size());
		return result;
	}

	bool SaveTextToFile(const std::string& path, const std::string& text, std::string& password,
		std::optional<Utils::FileVersion>* runningVersion = nullptr, bool allowOverwrite = false)
	{
		LOCKNOTEWINTRAITS wintraits;
		wintraits.m_nFontSize = m_nFontSize;
		wintraits.m_nWindowSizeX = m_nWindowSizeX;
		wintraits.m_nWindowSizeY = m_nWindowSizeY;
		wintraits.m_nLangId = m_nLanguage;
		wintraits.m_nKdfMode = static_cast<int>(m_kdfMode);
		wintraits.m_nThemeMode = m_nThemeMode;
		wintraits.m_wrap = m_isWordWrapEnabled;
		wintraits.m_toolbar = m_showFormatBar;
		wintraits.m_strFontName = m_strFontName;
		return Utils::SaveTextToFile(path, text, password, *this, &wintraits, m_isDarkThemeApplied, runningVersion, allowOverwrite);
	}

	void SetKdfMode(const int rawMode)
	{
		m_kdfMode = Utils::ParseKdfModeValue(rawMode);
	}

	int GetKdfMode() const
	{
		return static_cast<int>(m_kdfMode);
	}

	static ThemeMode ParseThemeMode(const int rawMode)
	{
		switch (rawMode)
		{
		case static_cast<int>(ThemeMode::Light):
			return ThemeMode::Light;
		case static_cast<int>(ThemeMode::Dark):
			return ThemeMode::Dark;
		case static_cast<int>(ThemeMode::System):
		default:
			return ThemeMode::System;
		}
	}

	int GetThemeMode() const
	{
		return m_nThemeMode;
	}

	void SetThemeMode(const int rawMode)
	{
		m_nThemeMode = static_cast<int>(ParseThemeMode(rawMode));
	}

	void ApplyPreferredUiLanguage(const WORD langId) const
	{
		const auto langIt = m_languages.find(langId);
		if (langIt == m_languages.end())
		{
			return;
		}

		DWORD languagesSet = 1;
		::SetProcessPreferredUILanguages(MUI_LANGUAGE_NAME, langIt->second.c_str(), &languagesSet);
	}

	std::wstring GetUiString(const UINT resourceId, const wchar_t* fallback) const
	{
		const std::wstring text = WSTR(resourceId);
		return text.empty() ? std::wstring(fallback) : text;
	}

	std::wstring GetFindPreviousMenuCaption() const
	{
		return GetUiString(IDS_MENUITEM_FINDPREVIOUS, L"Find previous\tShift+F3");
	}

	std::wstring GetReplaceMenuCaption() const
	{
		return GetUiString(IDS_MENUITEM_REPLACE_PANEL, L"Replace...\tCtrl+H");
	}

	std::wstring GetThemeMenuCaption() const
	{
		return GetUiString(IDS_MENU_THEME, L"Theme");
	}

	std::wstring GetThemeSystemCaption() const
	{
		return GetUiString(IDS_THEME_SYSTEM, L"System");
	}

	std::wstring GetThemeLightCaption() const
	{
		return GetUiString(IDS_THEME_LIGHT, L"Light");
	}

	std::wstring GetThemeDarkCaption() const
	{
		return GetUiString(IDS_THEME_DARK, L"Dark");
	}

	std::wstring GetEncryptionMenuCaption() const
	{
		return GetUiString(IDS_MENU_ENCRYPTION, L"Encryption");
	}

	std::wstring GetEncryptionModernCaption() const
	{
		return GetUiString(IDS_ENCRYPTION_MODERN, L"Modern encryption (scrypt)");
	}

	std::wstring GetEncryptionCompatibilityCaption() const
	{
		return GetUiString(IDS_ENCRYPTION_COMPATIBILITY, L"Compatibility encryption (PBKDF2-SHA256)");
	}

	std::wstring GetFindPanelMatchCaseCaption() const
	{
		return GetUiString(IDS_FIND_MATCH_CASE, L"Match case");
	}

	std::wstring GetFindPanelWrapCaption() const
	{
		return GetUiString(IDS_FIND_WRAP, L"Wrap around");
	}

	std::wstring GetFindPanelReplaceCaption() const
	{
		return GetUiString(IDS_FIND_REPLACE, L"Replace");
	}

	std::wstring GetFindPanelReplaceAllCaption() const
	{
		return GetUiString(IDS_FIND_REPLACE_ALL, L"Replace all");
	}

	std::wstring GetFindPanelFindCueText() const
	{
		return GetUiString(IDS_FIND_CUE, L"Find");
	}

	std::wstring GetFindPanelReplaceCueText() const
	{
		return GetUiString(IDS_REPLACE_CUE, L"Replace");
	}

	std::wstring GetFindPanelToggleTooltip() const
	{
		return GetUiString(IDS_FIND_TOGGLE_REPLACE_TOOLTIP, L"Show or hide replace");
	}

	std::wstring GetFindPanelFindNextTooltip() const
	{
		return GetUiString(IDS_FIND_NEXT_TOOLTIP, L"Find next");
	}

	std::wstring GetFindPanelFindPreviousTooltip() const
	{
		return GetUiString(IDS_FIND_PREVIOUS_TOOLTIP, L"Find previous");
	}

	std::wstring GetFindPanelOptionsTooltip() const
	{
		return GetUiString(IDS_FIND_OPTIONS_TOOLTIP, L"Search options");
	}

	std::wstring GetFindPanelCloseTooltip() const
	{
		return GetUiString(IDS_FIND_CLOSE_TOOLTIP, L"Close search");
	}

	std::wstring GetFindPanelFindInputTooltip() const
	{
		return GetUiString(IDS_FIND_INPUT_TOOLTIP, L"Search text");
	}

	std::wstring GetFindPanelReplaceInputTooltip() const
	{
		return GetUiString(IDS_REPLACE_INPUT_TOOLTIP, L"Replacement text");
	}

	bool IsWordWrapEnabled() const
	{
		return m_isWordWrapEnabled;
	}

	// These are view settings for this window. Leave Markdown font sizes and note metadata alone.
	void SetWordWrapEnabled(bool enabled)
	{
		if (!m_view.m_hWnd || m_isWordWrapEnabled == enabled) return;
		if (!::SendMessageW(m_view, EM_SETTARGETDEVICE, 0, enabled ? 0 : 1)) return;
		m_isWordWrapEnabled = enabled;
		::SendMessageW(m_view, EM_SHOWSCROLLBAR, SB_HORZ, !enabled);
		if (enabled)
		{
			POINT scroll{};
			::SendMessageW(m_view, EM_GETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&scroll));
			if (scroll.x)
			{
				scroll.x = 0;
				::SendMessageW(m_view, EM_SETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&scroll));
			}
		}
		UpdateStatusBar();
		m_view.Invalidate(FALSE);
	}

	LRESULT OnNoteWrap(WORD, WORD, HWND, BOOL&)
	{
		SetWordWrapEnabled(!IsWordWrapEnabled());
		m_bTraitsChanged = true;
		return 0;
	}

	void SetNoteZoom(int percent)
	{
		percent = std::clamp(percent, 50, 300);
		if (!m_view.m_hWnd || percent == m_noteZoom) return;
		if (::SendMessageW(m_view, EM_SETZOOM, percent, 100))
		{
			m_noteZoom = percent;
			UpdateStatusBar();
		}
	}

	LRESULT OnNoteZoom(WORD, WORD id, HWND, BOOL&)
	{
		m_zoomWheelDelta = 0;
		SetNoteZoom(id == ID_NOTE_ZOOM_RESET ? 100 : m_noteZoom + (id == ID_NOTE_ZOOM_IN ? kZoomStep : -kZoomStep));
		return 0;
	}

	bool IsHighContrastEnabled() const
	{
		HIGHCONTRASTW hc{ sizeof(hc) };
		if (!::SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0))
		{
			return false;
		}
		return (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
	}

	bool IsSystemDarkThemeEnabled() const
	{
		DWORD value = 1;
		DWORD valueSize = sizeof(value);
		const LSTATUS status = ::RegGetValueW(
			HKEY_CURRENT_USER,
			L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
			L"AppsUseLightTheme",
			RRF_RT_REG_DWORD,
			nullptr,
			&value,
			&valueSize);
		if (status != ERROR_SUCCESS)
		{
			return false;
		}
		return value == 0;
	}

	bool ShouldUseDarkTheme() const
	{
		if (IsHighContrastEnabled())
		{
			return false;
		}

		switch (ParseThemeMode(m_nThemeMode))
		{
		case ThemeMode::Dark:
			return true;
		case ThemeMode::Light:
			return false;
		case ThemeMode::System:
		default:
			return IsSystemDarkThemeEnabled();
		}
	}

	void ApplyTitleBarTheme()
	{
		using DwmSetWindowAttributeFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
		if (!m_hWnd)
		{
			return;
		}

		HMODULE hDwmApi = ::LoadLibraryW(L"dwmapi.dll");
		if (!hDwmApi)
		{
			return;
		}

		const auto dwmSetWindowAttribute = reinterpret_cast<DwmSetWindowAttributeFn>(
			::GetProcAddress(hDwmApi, "DwmSetWindowAttribute"));
		if (dwmSetWindowAttribute)
		{
			const BOOL useDark = m_isDarkThemeApplied ? TRUE : FALSE;
			constexpr DWORD DWMWA_USE_IMMERSIVE_DARK_MODE = 20;
			constexpr DWORD DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1 = 19;
			constexpr DWORD DWMWA_WINDOW_CORNER_PREFERENCE = 33;
			constexpr DWORD DWMWA_BORDER_COLOR = 34;
			constexpr DWORD DWMWA_CAPTION_COLOR = 35;
			constexpr DWORD DWMWA_TEXT_COLOR = 36;
			constexpr DWORD DWMWA_SYSTEMBACKDROP_TYPE = 38;
			constexpr DWORD DWMWA_MICA_EFFECT = 1029;
			constexpr DWORD DWMSBT_NONE = 1;
			const COLORREF captionColor = m_titleBarBackgroundColor;
			const COLORREF borderColor = DialogStyle::BlendColors(captionColor, m_topBarTextColor, m_isDarkThemeApplied ? 22 : 14);
			const COLORREF textColor = m_topBarTextColor;
			const DWORD cornerPreference = UseCustomTitleBar() ? 2U : 0U; // DWMWCP_ROUND / DWMWCP_DEFAULT
			const DWORD backdropType = DWMSBT_NONE;
			const BOOL micaEnabled = FALSE;
			dwmSetWindowAttribute(m_hWnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &useDark, sizeof(useDark));
			dwmSetWindowAttribute(m_hWnd, DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1, &useDark, sizeof(useDark));
			dwmSetWindowAttribute(m_hWnd, DWMWA_WINDOW_CORNER_PREFERENCE, &cornerPreference, sizeof(cornerPreference));
			dwmSetWindowAttribute(m_hWnd, DWMWA_BORDER_COLOR, &borderColor, sizeof(borderColor));
			dwmSetWindowAttribute(m_hWnd, DWMWA_CAPTION_COLOR, &captionColor, sizeof(captionColor));
			dwmSetWindowAttribute(m_hWnd, DWMWA_TEXT_COLOR, &textColor, sizeof(textColor));
			dwmSetWindowAttribute(m_hWnd, DWMWA_SYSTEMBACKDROP_TYPE, &backdropType, sizeof(backdropType));
			dwmSetWindowAttribute(m_hWnd, DWMWA_MICA_EFFECT, &micaEnabled, sizeof(micaEnabled));
		}

		::FreeLibrary(hDwmApi);
	}

	static void ApplyWindowThemeName(HWND window, LPCWSTR name)
	{
		if (window) ::SetWindowTheme(window, name, nullptr);
	}

	void ApplyEditorViewTheme() const
	{
		if (!m_view.m_hWnd) return;
		ApplyDarkModeForWindow(m_view);
		DialogStyle::ApplyExplorerTheme(m_view, m_isDarkThemeApplied);
	}

	void ApplyStatusBarTheme() const
	{
		// The owner-drawn status bar supplies its own borders and separators.
		if (m_hWndStatusBar)
		{
			::SetWindowTheme(m_hWndStatusBar, L"", L"");
			::SendMessageW(m_hWndStatusBar, SB_SETBKCOLOR, 0, static_cast<LPARAM>(m_statusBarBackgroundColor));
		}
	}

	void NormalizeStatusBarStyles() const
	{
		if (m_hWndStatusBar == nullptr)
		{
			return;
		}

		const LONG_PTR style = ::GetWindowLongPtrW(m_hWndStatusBar, GWL_STYLE);
		::SetWindowLongPtrW(
			m_hWndStatusBar,
			GWL_STYLE,
			(style & ~SBARS_SIZEGRIP & ~WS_BORDER) | CCS_NODIVIDER);

		const LONG_PTR exStyle = ::GetWindowLongPtrW(m_hWndStatusBar, GWL_EXSTYLE);
		::SetWindowLongPtrW(
			m_hWndStatusBar,
			GWL_EXSTYLE,
			exStyle & ~WS_EX_CLIENTEDGE & ~WS_EX_STATICEDGE & ~WS_EX_WINDOWEDGE);

		::SetWindowPos(
			m_hWndStatusBar,
			nullptr,
			0,
			0,
			0,
			0,
			SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
	}

	void ApplyDarkModeForWindow(HWND hWndTarget) const
	{
		using AllowDarkModeForWindowFn = BOOL(WINAPI*)(HWND, BOOL);
		if (hWndTarget == nullptr)
		{
			return;
		}

		HMODULE hUxTheme = ::LoadLibraryW(L"uxtheme.dll");
		if (!hUxTheme)
		{
			return;
		}

		const auto allowDarkModeForWindow = reinterpret_cast<AllowDarkModeForWindowFn>(
			::GetProcAddress(hUxTheme, MAKEINTRESOURCEA(133)));
		if (allowDarkModeForWindow)
		{
			allowDarkModeForWindow(hWndTarget, m_isDarkThemeApplied ? TRUE : FALSE);
		}

		::FreeLibrary(hUxTheme);
	}

	static LPCWSTR GetChromeResizeOwnerPropName()
	{
		return L"LockNote2.ChromeResizeOwner";
	}

	static LPCWSTR GetChromeResizeOriginalProcPropName()
	{
		return L"LockNote2.ChromeResizeOriginalProc";
	}

	void AttachChromeResizeSubclass(HWND hChild)
	{
		if (hChild == nullptr || !::IsWindow(hChild))
		{
			return;
		}

		const auto currentProc = reinterpret_cast<WNDPROC>(::GetWindowLongPtrW(hChild, GWLP_WNDPROC));
		const auto resizeProc = static_cast<WNDPROC>(&CMainFrame::ChromeResizeWindowProc);
		if (currentProc == resizeProc)
		{
			::SetPropW(hChild, GetChromeResizeOwnerPropName(), reinterpret_cast<HANDLE>(this));
			return;
		}

		::SetPropW(hChild, GetChromeResizeOwnerPropName(), reinterpret_cast<HANDLE>(this));
		::SetPropW(hChild, GetChromeResizeOriginalProcPropName(), reinterpret_cast<HANDLE>(currentProc));
		::SetWindowLongPtrW(hChild, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(resizeProc));
	}

	void DetachChromeResizeSubclass(HWND hChild) const
	{
		if (hChild == nullptr || !::IsWindow(hChild))
		{
			return;
		}

		const auto resizeProc = static_cast<WNDPROC>(&CMainFrame::ChromeResizeWindowProc);
		const auto currentProc = reinterpret_cast<WNDPROC>(::GetWindowLongPtrW(hChild, GWLP_WNDPROC));
		const auto originalProc = reinterpret_cast<WNDPROC>(::GetPropW(hChild, GetChromeResizeOriginalProcPropName()));
		if (currentProc == resizeProc && originalProc != nullptr)
		{
			::SetWindowLongPtrW(hChild, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(originalProc));
		}

		::RemovePropW(hChild, GetChromeResizeOwnerPropName());
		::RemovePropW(hChild, GetChromeResizeOriginalProcPropName());
	}

	// Multiline EDIT has no cue banner. Keep the hint outside the note and its undo stack.
	void DrawEditorHint(HDC dc) const
	{
		RECT bounds{};
		::SendMessageW(m_view.m_hWnd, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&bounds));
		const int dpi = static_cast<int>(GetWindowDpiValue(m_hWnd));
		bounds.left += MulDiv(3, dpi, 96);
		const HFONT font = m_fontFindPanelText.m_hFont ? static_cast<HFONT>(m_fontFindPanelText) : GetUiFontHandle();
		const auto previousFont = ::SelectObject(dc, font);
		const int previousMode = ::SetBkMode(dc, TRANSPARENT);
		const auto previousColor = ::SetTextColor(dc, m_statusBarTextColor);
		const auto split = m_editorHint.find_first_of(L"\r\n");
		const int height = ::DrawTextW(dc, m_editorHint.c_str(), static_cast<int>(split),
			&bounds, DT_WORDBREAK | DT_NOPREFIX);
		const auto next = m_editorHint.find_first_not_of(L"\r\n", split);
		if (next != std::wstring::npos)
		{
			bounds.top += height + MulDiv(6, dpi, 96);
			::SelectObject(dc, GetUiFontHandle());
			::DrawTextW(dc, m_editorHint.c_str() + next, -1, &bounds, DT_WORDBREAK | DT_NOPREFIX);
		}
		::SetTextColor(dc, previousColor);
		::SetBkMode(dc, previousMode);
		::SelectObject(dc, previousFont);
	}

	static LRESULT CALLBACK ChromeResizeWindowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
	{
		auto* self = reinterpret_cast<CMainFrame*>(::GetPropW(hWnd, GetChromeResizeOwnerPropName()));
		auto originalProc = reinterpret_cast<WNDPROC>(::GetPropW(hWnd, GetChromeResizeOriginalProcPropName()));

		if (self && hWnd == self->m_hWndStatusBar)
		{
			if (uMsg == WM_ERASEBKGND) return TRUE;
			if (uMsg == WM_PAINT)
			{
				CPaintDC dc(hWnd);
				self->PaintStatusBar(dc);
				return 0;
			}
			if (uMsg == WM_PRINTCLIENT)
			{
				self->PaintStatusBar(reinterpret_cast<HDC>(wParam));
				return 0;
			}
		}

		if (uMsg == WM_NCHITTEST && self != nullptr)
		{
			const POINT ptScreen{
				GET_X_LPARAM(lParam),
				GET_Y_LPARAM(lParam)
			};
			POINT ptClient = ptScreen;
			::ScreenToClient(self->m_hWnd, &ptClient);
			const int resizeHit = self->HitTestWindowResizeEdges(ptClient, false);
			if (resizeHit != HTCLIENT)
			{
				// Hand edge hit-testing back to the frame so system sizing targets the top-level window.
				return HTTRANSPARENT;
			}
		}

		if (uMsg == WM_NCDESTROY)
		{
			::RemovePropW(hWnd, GetChromeResizeOwnerPropName());
			::RemovePropW(hWnd, GetChromeResizeOriginalProcPropName());
		}

		if (originalProc != nullptr)
		{
			if (self && hWnd == self->m_view.m_hWnd)
			{
				if (uMsg == WM_MOUSEWHEEL && (GET_KEYSTATE_WPARAM(wParam) & MK_CONTROL))
				{
					// Precision wheels can send a fraction of one notch.
					self->m_zoomWheelDelta += GET_WHEEL_DELTA_WPARAM(wParam);
					const int steps = self->m_zoomWheelDelta / WHEEL_DELTA;
					self->m_zoomWheelDelta %= WHEEL_DELTA;
					if (steps) self->SetNoteZoom(self->m_noteZoom + steps * kZoomStep);
					return 0;
				}
				if (uMsg == WM_KILLFOCUS || (uMsg == WM_KEYUP && wParam == VK_CONTROL))
					self->m_zoomWheelDelta = 0;
				if (uMsg == WM_CONTEXTMENU)
				{
					self->EditorContext(lParam);
					return 0;
				}
				self->BeforeHistoryEdit(uMsg, wParam);
				if (uMsg == WM_IME_STARTCOMPOSITION) self->m_composing = true;
				if (uMsg == WM_IME_ENDCOMPOSITION)
				{
					self->m_composing = false;
					::SetTimer(self->m_hWnd, kMarkdownTimer, 16, nullptr);
				}
				// RichEdit also auto-detects RTF in EM_REPLACESEL. Route all literal
				// replacements through the explicit Unicode text stream.
				if ((uMsg == EM_REPLACESEL || uMsg == WM_SETTEXT) && lParam)
					return LockNote::LoadEditorText(hWnd, reinterpret_cast<LPCWSTR>(lParam), uMsg == EM_REPLACESEL);
				if (uMsg == WM_COPY || uMsg == WM_CUT) self->RefreshMarkdown(false);
				if (uMsg == WM_PASTE)
					return ::SendMessageW(hWnd, EM_PASTESPECIAL, CF_UNICODETEXT, 0);
			}
			const LRESULT result = ::CallWindowProcW(originalProc, hWnd, uMsg, wParam, lParam);
			if (self && hWnd == self->m_view.m_hWnd &&
				(uMsg == WM_SIZE || uMsg == EM_SETZOOM || uMsg == EM_SETTARGETDEVICE) &&
				self->m_markdown.hasTables() && !self->m_ignoreEditNotifications && !self->m_composing)
				::SetTimer(self->m_hWnd, kMarkdownTimer, 16, nullptr);
			if (self && self->m_isDarkThemeApplied && (uMsg == WM_PAINT || uMsg == WM_PRINTCLIENT) &&
				(hWnd == self->m_hFindPanelFindEdit || hWnd == self->m_hFindPanelReplaceEdit) &&
				::GetFocus() != hWnd && ::GetWindowTextLengthW(hWnd) == 0)
			{
				HDC dc = wParam ? reinterpret_cast<HDC>(wParam) : ::GetDC(hWnd);
				if (dc)
				{
					const int state = ::SaveDC(dc);
					RECT rc{};
					::SendMessageW(hWnd, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&rc));
					::SelectObject(dc, reinterpret_cast<HFONT>(::SendMessageW(hWnd, WM_GETFONT, 0, 0)));
					::SetTextColor(dc, self->m_statusBarTextColor);
					::SetBkMode(dc, TRANSPARENT);
					const auto hint = hWnd == self->m_hFindPanelFindEdit ?
						self->GetFindPanelFindCueText() : self->GetFindPanelReplaceCueText();
					::DrawTextW(dc, hint.c_str(), -1, &rc, DT_NOPREFIX | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
					::RestoreDC(dc, state);
					if (!wParam) ::ReleaseDC(hWnd, dc);
				}
			}
			if ((uMsg == WM_PAINT || uMsg == WM_PRINTCLIENT) && self && hWnd == self->m_view.m_hWnd &&
				(self->m_showEditorHint || (!self->m_markdownChanged && self->m_markdown.hasTables())))
			{
				HDC dc = wParam ? reinterpret_cast<HDC>(wParam) : ::GetDC(hWnd);
				if (dc)
				{
					if (self->m_showEditorHint && ::GetWindowTextLengthW(hWnd) == 0) self->DrawEditorHint(dc);
					else if (!self->m_markdownChanged)
						self->m_markdown.drawTables(hWnd, dc, self->m_findPanelAccentColor, self->m_viewBackgroundColor, self->m_findPanelInputBorderColor);
					if (!wParam)
					{
						::ReleaseDC(hWnd, dc);
					}
				}
			}
			return result;
		}
		return ::DefWindowProcW(hWnd, uMsg, wParam, lParam);
	}

	void ApplyWindowDarkFrame(HWND hWndTarget) const
	{
		using DwmSetWindowAttributeFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
		if (hWndTarget == nullptr)
		{
			return;
		}

		HMODULE hDwmApi = ::LoadLibraryW(L"dwmapi.dll");
		if (!hDwmApi)
		{
			return;
		}

		const auto dwmSetWindowAttribute = reinterpret_cast<DwmSetWindowAttributeFn>(
			::GetProcAddress(hDwmApi, "DwmSetWindowAttribute"));
		if (dwmSetWindowAttribute)
		{
			const BOOL useDark = m_isDarkThemeApplied ? TRUE : FALSE;
			constexpr DWORD DWMWA_USE_IMMERSIVE_DARK_MODE = 20;
			constexpr DWORD DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1 = 19;
			constexpr DWORD DWMWA_SYSTEMBACKDROP_TYPE = 38;
			constexpr DWORD DWMWA_MICA_EFFECT = 1029;
			constexpr DWORD DWMSBT_NONE = 1;
			dwmSetWindowAttribute(hWndTarget, DWMWA_USE_IMMERSIVE_DARK_MODE, &useDark, sizeof(useDark));
			dwmSetWindowAttribute(hWndTarget, DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1, &useDark, sizeof(useDark));
			const DWORD backdropType = DWMSBT_NONE;
			dwmSetWindowAttribute(hWndTarget, DWMWA_SYSTEMBACKDROP_TYPE, &backdropType, sizeof(backdropType));
			const BOOL micaEnabled = FALSE;
			dwmSetWindowAttribute(hWndTarget, DWMWA_MICA_EFFECT, &micaEnabled, sizeof(micaEnabled));
		}

		::FreeLibrary(hDwmApi);
	}

	void ApplyPopupMenuTheme() const
	{
		using SetPreferredAppModeFn = int(WINAPI*)(int);
		using FlushMenuThemesFn = void(WINAPI*)();

		HMODULE hUxTheme = ::LoadLibraryW(L"uxtheme.dll");
		if (!hUxTheme)
		{
			return;
		}

		const auto setPreferredAppMode = reinterpret_cast<SetPreferredAppModeFn>(::GetProcAddress(hUxTheme, MAKEINTRESOURCEA(135)));
		const auto flushMenuThemes = reinterpret_cast<FlushMenuThemesFn>(::GetProcAddress(hUxTheme, MAKEINTRESOURCEA(136)));
		if (setPreferredAppMode)
		{
			constexpr int AppModeDefault = 0;
			constexpr int AppModeForceDark = 2;
			setPreferredAppMode(m_isDarkThemeApplied ? AppModeForceDark : AppModeDefault);
		}
		if (flushMenuThemes)
		{
			flushMenuThemes();
		}

		::FreeLibrary(hUxTheme);
	}

	void ApplyTheme()
	{
		InitializeThemeColors();
		ApplyThemeToWindows();
	}

	void InitializeThemeColors()
	{
		m_isDarkThemeApplied = ShouldUseDarkTheme();
		if (m_isDarkThemeApplied)
		{
			m_viewTextColor = RGB(236, 240, 245);
			m_viewBackgroundColor = RGB(28, 31, 36);
			m_frameBackgroundColor = RGB(28, 31, 36);
			m_titleBarBackgroundColor = RGB(35, 39, 45);
			m_topBarBackgroundColor = RGB(35, 39, 45);
			m_topBarTextColor = RGB(236, 240, 245);
			m_topBarHoverColor = RGB(51, 60, 72);
			m_topBarPressedColor = RGB(63, 76, 91);
			m_topBarDividerColor = RGB(48, 54, 62);
			m_statusBarBackgroundColor = m_topBarBackgroundColor;
			m_statusBarDividerColor = RGB(48, 54, 62);
			m_statusBarTextColor = RGB(169, 180, 193);
			m_findPanelBackgroundColor = RGB(35, 39, 45);
			m_findPanelBorderColor = RGB(74, 76, 80);
			m_findPanelButtonHoverColor = m_topBarHoverColor;
			m_findPanelButtonPressedColor = m_topBarPressedColor;
			m_findPanelButtonTextColor = m_topBarTextColor;
			m_findPanelInputBackgroundColor = RGB(28, 31, 36);
			m_findPanelInputBorderColor = RGB(103, 117, 131);
			m_findPanelAccentColor = RGB(116, 193, 255);
			m_findPanelPopupBackgroundColor = m_topBarBackgroundColor;
			m_findPanelPopupBorderColor = RGB(74, 76, 80);
			m_findPanelPopupHoverColor = m_topBarHoverColor;
		}
		else
		{
			m_viewTextColor = ::GetSysColor(COLOR_WINDOWTEXT);
			m_viewBackgroundColor = ::GetSysColor(COLOR_WINDOW);
			m_frameBackgroundColor = RGB(245, 247, 250);
			m_titleBarBackgroundColor = RGB(245, 247, 250);
			m_topBarBackgroundColor = RGB(245, 247, 250);
			m_topBarTextColor = RGB(27, 34, 44);
			m_topBarHoverColor = RGB(230, 238, 246);
			m_topBarPressedColor = RGB(214, 225, 238);
			m_topBarDividerColor = RGB(208, 212, 219);
			m_statusBarBackgroundColor = m_topBarBackgroundColor;
			m_statusBarDividerColor = RGB(216, 220, 227);
			m_statusBarTextColor = RGB(83, 96, 114);
			m_findPanelBackgroundColor = RGB(244, 246, 250);
			m_findPanelBorderColor = RGB(205, 210, 219);
			m_findPanelButtonHoverColor = m_topBarHoverColor;
			m_findPanelButtonPressedColor = m_topBarPressedColor;
			m_findPanelButtonTextColor = m_topBarTextColor;
			m_findPanelInputBackgroundColor = RGB(255, 255, 255);
			m_findPanelInputBorderColor = RGB(130, 141, 154);
			m_findPanelAccentColor = RGB(0, 103, 184);
			m_findPanelPopupBackgroundColor = RGB(252, 253, 255);
			m_findPanelPopupBorderColor = RGB(205, 210, 219);
			m_findPanelPopupHoverColor = m_topBarHoverColor;
		}

		if (m_viewBackgroundBrush.m_hBrush)
		{
			m_viewBackgroundBrush.DeleteObject();
		}
		m_viewBackgroundBrush.CreateSolidBrush(m_viewBackgroundColor);

		if (m_frameBackgroundBrush.m_hBrush)
		{
			m_frameBackgroundBrush.DeleteObject();
		}
		m_frameBackgroundBrush.CreateSolidBrush(m_frameBackgroundColor);
		if (m_statusBarBackgroundBrush.m_hBrush)
		{
			m_statusBarBackgroundBrush.DeleteObject();
		}
		m_statusBarBackgroundBrush.CreateSolidBrush(m_statusBarBackgroundColor);
		if (m_findPanelInputBrush.m_hBrush)
		{
			m_findPanelInputBrush.DeleteObject();
		}
		m_findPanelInputBrush.CreateSolidBrush(m_findPanelInputBackgroundColor);
		ApplyTitleBarTheme();
	}

	void ApplyThemeToWindows()
	{
		RefreshEditorTools();
		DialogStyle::ApplyExplorerTheme(m_hWnd, m_isDarkThemeApplied);
		ApplyEditorViewTheme();
		NormalizeStatusBarStyles();
		ApplyStatusBarTheme();

		ApplyPopupMenuTheme();
		EnsureFindPanelControlsCreated();
		ApplyFindPanelFontsAndTexts();
		UpdateFindPanelVisibility();
		const std::array<HWND, 2> findEdits{
			m_hFindPanelFindEdit,
			m_hFindPanelReplaceEdit
		};
		for (const HWND hWndEdit : findEdits)
		{
			if (hWndEdit != nullptr)
			{
				ApplyDarkModeForWindow(hWndEdit);
				DialogStyle::ApplyExplorerTheme(hWndEdit, m_isDarkThemeApplied);
			}
		}
		const std::array<HWND, 9> findButtons{
			m_hFindPanelToggleButton,
			m_hFindPanelFindNextButton,
			m_hFindPanelFindPrevButton,
			m_hFindPanelOptionsButton,
			m_hFindPanelCloseButton,
			m_hFindPanelReplaceButton,
			m_hFindPanelReplaceAllButton,
			m_hFindPanelOptionMatchCaseButton,
			m_hFindPanelOptionWrapButton
		};
		for (const HWND hWndButton : findButtons)
		{
			if (hWndButton != nullptr)
			{
				ApplyDarkModeForWindow(hWndButton);
				ApplyWindowThemeName(hWndButton, m_isDarkThemeApplied ? L"" : L"Explorer");
			}
		}
		if (m_hFindPanelStatusLabel != nullptr)
		{
			ApplyDarkModeForWindow(m_hFindPanelStatusLabel);
			ApplyWindowThemeName(m_hFindPanelStatusLabel, L"");
		}
		if (m_hFindPanelBackgroundHost != nullptr)
		{
			ApplyDarkModeForWindow(m_hFindPanelBackgroundHost);
			ApplyWindowThemeName(m_hFindPanelBackgroundHost, L"");
		}
		if (m_hFindPanelOptionsPopup != nullptr)
		{
			ApplyDarkModeForWindow(m_hFindPanelOptionsPopup);
			ApplyWindowThemeName(m_hFindPanelOptionsPopup, L"");
		}

		Invalidate(FALSE);
		if (m_view.m_hWnd)
		{
			m_view.Invalidate();
		}
		if (m_hWndStatusBar)
		{
			::InvalidateRect(m_hWndStatusBar, nullptr, FALSE);
		}
		::SendMessageW(m_view, EM_SETBKGNDCOLOR, 0, m_viewBackgroundColor);
		RefreshMarkdown(true);
		InvalidateTopBar();
	}

	HMENU GetMainMenuHandle() const
	{
		if (m_hMainMenu != nullptr)
		{
			return m_hMainMenu;
		}
		return ::GetMenu(m_hWnd);
	}

	void InvalidateTopBar()
	{
		if (!m_hWnd)
		{
			return;
		}
		RECT rc{};
		::GetClientRect(m_hWnd, &rc);
		rc.bottom = m_nTopBarHeight;
		::InvalidateRect(m_hWnd, &rc, FALSE);
	}

	bool UseCustomTitleBar() const
	{
		return true;
	}

	bool IsPointInTitleBar(const POINT& ptClient) const
	{
		return UseCustomTitleBar() && ptClient.y >= 0 && ptClient.y < m_nTopTitleBarHeight;
	}

	bool IsPointInMenuBar(const POINT& ptClient) const
	{
		if (ptClient.y < 0 || ptClient.y >= m_nTopBarHeight)
		{
			return false;
		}
		for (const RECT& rcButton : m_topMenuButtonRects)
		{
			if (::PtInRect(&rcButton, ptClient))
			{
				return true;
			}
		}
		return false;
	}

	int HitTestTitleBarButton(const POINT& ptClient) const
	{
		if (!IsPointInTitleBar(ptClient))
		{
			return -1;
		}

		for (int index = 0; index < kTitleBarButtonCount; ++index)
		{
			if (!::IsRectEmpty(&m_titleBarButtonRects[static_cast<size_t>(index)]) &&
				::PtInRect(&m_titleBarButtonRects[static_cast<size_t>(index)], ptClient))
			{
				return index;
			}
		}

		return -1;
	}

	HFONT GetUiFontHandle() const
	{
		if (m_fontUi.m_hFont != nullptr)
		{
			return m_fontUi;
		}
		return static_cast<HFONT>(::GetStockObject(DEFAULT_GUI_FONT));
	}

	HFONT GetToolbarIconFontHandle() const
	{
		if (m_fontToolbarIcons.m_hFont != nullptr)
		{
			return m_fontToolbarIcons;
		}
		return GetUiFontHandle();
	}

	HFONT GetTitleBarIconFontHandle() const
	{
		if (m_fontTitleBarIcons.m_hFont != nullptr)
		{
			return m_fontTitleBarIcons;
		}
		return GetToolbarIconFontHandle();
	}

	void UpdateDocumentState(int length)
	{
		const bool modified = m_view.GetModify() || m_passwordChanged || (m_kdfChanged && !m_password.empty());
		if (modified != m_titleModified)
		{
			m_titleModified = modified;
			SetWindowTextW((modified ? L"* " + m_topBarTitleText : m_topBarTitleText).c_str());
			InvalidateTopBar();
		}
		const bool showHint = length == 0 && m_password.empty() && m_documentPath.empty() && m_text.empty();
		if (showHint != m_showEditorHint)
		{
			m_showEditorHint = showHint;
			m_view.Invalidate();
		}
	}

	struct FontFaceProbeData
	{
		const wchar_t* targetFace;
		bool found;
	};

	static int CALLBACK EnumFontFaceProbeProc(
		const LOGFONTW* lpelfe,
		const TEXTMETRICW* /*lpntme*/,
		DWORD /*FontType*/,
		LPARAM lParam)
	{
		auto* probe = reinterpret_cast<FontFaceProbeData*>(lParam);
		if (probe == nullptr || lpelfe == nullptr || probe->targetFace == nullptr)
		{
			return 0;
		}

		if (_wcsicmp(lpelfe->lfFaceName, probe->targetFace) == 0)
		{
			probe->found = true;
			return 0;
		}
		return 1;
	}

	static bool IsFontFaceAvailable(const wchar_t* faceName)
	{
		if (faceName == nullptr || faceName[0] == L'\0')
		{
			return false;
		}

		HDC hdcScreen = ::GetDC(nullptr);
		if (hdcScreen == nullptr)
		{
			return false;
		}

		LOGFONTW lf{};
		lf.lfCharSet = DEFAULT_CHARSET;
		wcsncpy_s(lf.lfFaceName, faceName, _TRUNCATE);
		FontFaceProbeData probe{ faceName, false };
		::EnumFontFamiliesExW(hdcScreen, &lf, EnumFontFaceProbeProc, reinterpret_cast<LPARAM>(&probe), 0);
		::ReleaseDC(nullptr, hdcScreen);
		return probe.found;
	}

	static UINT GetWindowDpiValue(HWND hWnd)
	{
		HMODULE hUser32 = ::GetModuleHandleW(L"user32.dll");
		if (hUser32 != nullptr)
		{
			using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
			const auto getDpiForWindow = reinterpret_cast<GetDpiForWindowFn>(
				::GetProcAddress(hUser32, "GetDpiForWindow"));
			if (getDpiForWindow != nullptr && hWnd != nullptr)
			{
				return (std::max)(96U, getDpiForWindow(hWnd));
			}
		}

		const SIZE systemDpi = GetSystemDpi();
		return static_cast<UINT>((std::max)(systemDpi.cx, 96L));
	}

	static int GetSystemMetricForDpi(const int index, const UINT dpi)
	{
		HMODULE hUser32 = ::GetModuleHandleW(L"user32.dll");
		if (hUser32 != nullptr)
		{
			using GetSystemMetricsForDpiFn = int(WINAPI*)(int, UINT);
			const auto getSystemMetricsForDpi = reinterpret_cast<GetSystemMetricsForDpiFn>(
				::GetProcAddress(hUser32, "GetSystemMetricsForDpi"));
			if (getSystemMetricsForDpi != nullptr)
			{
				return getSystemMetricsForDpi(index, (std::max)(dpi, 96U));
			}
		}

		return MulDiv(::GetSystemMetrics(index), static_cast<int>((std::max)(dpi, 96U)), 96);
	}

	static int GetCaptionButtonWidthForDpi(const int dpiX)
	{
		return GetSystemMetricForDpi(SM_CXSIZE, static_cast<UINT>((std::max)(dpiX, 96)));
	}

	static int GetResizeBorderThicknessXForDpi(const UINT dpi)
	{
		return GetSystemMetricForDpi(SM_CXFRAME, dpi) + GetSystemMetricForDpi(SM_CXPADDEDBORDER, dpi);
	}

	static int GetResizeBorderThicknessYForDpi(const UINT dpi)
	{
		return GetSystemMetricForDpi(SM_CYFRAME, dpi) + GetSystemMetricForDpi(SM_CXPADDEDBORDER, dpi);
	}

	void GetClientResizeInsetsForLayout(const int /*dpiX*/, const int /*dpiY*/, int& insetX, int& insetBottom) const
	{
		insetX = 0;
		insetBottom = 0;
		if (!UseCustomTitleBar() || !m_hWnd || ::IsZoomed(m_hWnd))
		{
			return;
		}

		const UINT dpiWindow = GetWindowDpiValue(m_hWnd);
		insetX = (std::max)(
			1,
			GetResizeBorderThicknessXForDpi(dpiWindow));
		insetBottom = (std::max)(
			1,
			GetResizeBorderThicknessYForDpi(dpiWindow));
	}

	int HitTestWindowResizeEdges(const POINT& ptClient, const bool includeTopEdge) const
	{
		if (!UseCustomTitleBar() || !m_hWnd || ::IsZoomed(m_hWnd))
		{
			return HTCLIENT;
		}

		const UINT dpi = GetWindowDpiValue(m_hWnd);
		const int resizeBorderX = (std::max)(1, GetResizeBorderThicknessXForDpi(dpi));
		const int resizeBorderY = (std::max)(1, GetResizeBorderThicknessYForDpi(dpi));
		RECT rcClient{};
		::GetClientRect(m_hWnd, &rcClient);

		const bool isLeft = ptClient.x < (rcClient.left + resizeBorderX);
		const bool isRight = ptClient.x >= (rcClient.right - resizeBorderX);
		const bool isTop = includeTopEdge && ptClient.y < (rcClient.top + resizeBorderY);
		const bool isBottom = ptClient.y >= (rcClient.bottom - resizeBorderY);

		if (isTop && isLeft)
		{
			return HTTOPLEFT;
		}
		if (isTop && isRight)
		{
			return HTTOPRIGHT;
		}
		if (isBottom && isLeft)
		{
			return HTBOTTOMLEFT;
		}
		if (isBottom && isRight)
		{
			return HTBOTTOMRIGHT;
		}
		if (isTop)
		{
			return HTTOP;
		}
		if (isLeft)
		{
			return HTLEFT;
		}
		if (isRight)
		{
			return HTRIGHT;
		}
		if (isBottom)
		{
			return HTBOTTOM;
		}

		return HTCLIENT;
	}

	void UpdateWindowFrameStyle() const
	{
		if (!m_hWnd || !UseCustomTitleBar())
		{
			return;
		}

		const LONG_PTR currentStyle = ::GetWindowLongPtrW(m_hWnd, GWL_STYLE);
		const LONG_PTR targetStyle =
			(currentStyle | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_CLIPCHILDREN | WS_CLIPSIBLINGS) &
			~static_cast<LONG_PTR>(WS_CAPTION);
		if (targetStyle != currentStyle)
		{
			::SetWindowLongPtrW(m_hWnd, GWL_STYLE, targetStyle);
		}
	}

	void UpdateCustomChromeFrame() const
	{
		using DwmExtendFrameIntoClientAreaFn = HRESULT(WINAPI*)(HWND, const void*);
		if (!m_hWnd || !UseCustomTitleBar())
		{
			return;
		}

		HMODULE hDwmApi = ::LoadLibraryW(L"dwmapi.dll");
		if (hDwmApi == nullptr)
		{
			return;
		}

		const auto dwmExtendFrameIntoClientArea = reinterpret_cast<DwmExtendFrameIntoClientAreaFn>(
			::GetProcAddress(hDwmApi, "DwmExtendFrameIntoClientArea"));
		if (dwmExtendFrameIntoClientArea != nullptr)
		{
			struct DwmMargins
			{
				int cxLeftWidth;
				int cxRightWidth;
				int cyTopHeight;
				int cyBottomHeight;
			};

			const DwmMargins margins{
				0,
				0,
				0,
				0
			};
			dwmExtendFrameIntoClientArea(m_hWnd, &margins);
		}

		::FreeLibrary(hDwmApi);
	}

	static LPCWSTR GetUiStateRegistryPath()
	{
		return L"Software\\Steganos\\LockNote2";
	}

	bool LoadWindowSizeFromRegistry()
	{
		CRegKey key;
		if (key.Open(HKEY_CURRENT_USER, GetUiStateRegistryPath(), KEY_READ) != ERROR_SUCCESS)
		{
			return false;
		}

		DWORD width = 0;
		DWORD height = 0;
		if (key.QueryDWORDValue(L"WindowWidth", width) != ERROR_SUCCESS ||
			key.QueryDWORDValue(L"WindowHeight", height) != ERROR_SUCCESS)
		{
			return false;
		}

		if (width < static_cast<DWORD>(kStoredWindowMinWidth) ||
			height < static_cast<DWORD>(kStoredWindowMinHeight))
		{
			return false;
		}

		m_nWindowSizeX = static_cast<int>(width);
		m_nWindowSizeY = static_cast<int>(height);
		return true;
	}

	void SaveWindowSizeToRegistry() const
	{
		if (m_nWindowSizeX < kStoredWindowMinWidth || m_nWindowSizeY < kStoredWindowMinHeight)
		{
			return;
		}

		CRegKey key;
		if (key.Create(HKEY_CURRENT_USER, GetUiStateRegistryPath()) != ERROR_SUCCESS)
		{
			return;
		}

		key.SetDWORDValue(L"WindowWidth", static_cast<DWORD>(m_nWindowSizeX));
		key.SetDWORDValue(L"WindowHeight", static_cast<DWORD>(m_nWindowSizeY));
	}

	static SIZE GetSystemDpi()
	{
		SIZE dpi{ 96, 96 };
		HDC hdcScreen = ::GetDC(nullptr);
		if (hdcScreen != nullptr)
		{
			dpi.cx = (std::max)(96, GetDeviceCaps(hdcScreen, LOGPIXELSX));
			dpi.cy = (std::max)(96, GetDeviceCaps(hdcScreen, LOGPIXELSY));
			::ReleaseDC(nullptr, hdcScreen);
		}
		return dpi;
	}

	static RECT GetPreferredWorkAreaRect()
	{
		POINT anchorPoint{};
		if (!::GetCursorPos(&anchorPoint))
		{
			anchorPoint = POINT{ 0, 0 };
		}

		HMONITOR hMonitor = ::MonitorFromPoint(anchorPoint, MONITOR_DEFAULTTONEAREST);
		MONITORINFO monitorInfo{ sizeof(monitorInfo) };
		if (hMonitor != nullptr && ::GetMonitorInfoW(hMonitor, &monitorInfo))
		{
			return monitorInfo.rcWork;
		}

		return RECT{
			0,
			0,
			::GetSystemMetrics(SM_CXSCREEN),
			::GetSystemMetrics(SM_CYSCREEN)
		};
	}

	void ClampWindowSizeToWorkArea(const RECT& rcWork)
	{
		const int workWidth = (std::max)(1, static_cast<int>(rcWork.right - rcWork.left));
		const int workHeight = (std::max)(1, static_cast<int>(rcWork.bottom - rcWork.top));
		const int systemMinWidth = ::GetSystemMetrics(SM_CXMINTRACK);
		const int systemMinHeight = ::GetSystemMetrics(SM_CYMINTRACK);
		const int minWidth = (std::min)((std::max)(kStoredWindowMinWidth, systemMinWidth), workWidth);
		const int minHeight = (std::min)((std::max)(kStoredWindowMinHeight, systemMinHeight), workHeight);

		m_nWindowSizeX = (std::clamp)(m_nWindowSizeX, minWidth, workWidth);
		m_nWindowSizeY = (std::clamp)(m_nWindowSizeY, minHeight, workHeight);
	}

	void PrepareInitialWindowSizeForCreate()
	{
		if (m_hasPreparedInitialWindowSize)
		{
			return;
		}

		m_hasLoadedPersistedWindowSize = LoadWindowSizeFromRegistry();
		if (!m_hasLoadedPersistedWindowSize &&
			m_nWindowSizeX == DEFAULT_WIDTH &&
			m_nWindowSizeY == DEFAULT_HEIGHT)
		{
			const SIZE dpi = GetSystemDpi();
			m_nWindowSizeX = MulDiv(m_nWindowSizeX, dpi.cx, 96);
			m_nWindowSizeY = MulDiv(m_nWindowSizeY, dpi.cy, 96);
		}

		ClampWindowSizeToWorkArea(GetPreferredWorkAreaRect());
		m_hasPreparedInitialWindowSize = true;
	}

	void ClampWindowSizeToCurrentWorkArea()
	{
		if (!m_hWnd)
		{
			return;
		}

		HMONITOR hMonitor = ::MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTONEAREST);
		MONITORINFO monitorInfo{ sizeof(monitorInfo) };
		if (hMonitor == nullptr || !::GetMonitorInfoW(hMonitor, &monitorInfo))
		{
			return;
		}

		ClampWindowSizeToWorkArea(monitorInfo.rcWork);
	}

	void CaptureCurrentWindowSizeIfRestored()
	{
		if (!m_hWnd || !::IsWindow(m_hWnd))
		{
			return;
		}

		WINDOWPLACEMENT placement{};
		placement.length = sizeof(placement);
		if (!::GetWindowPlacement(m_hWnd, &placement))
		{
			return;
		}
		if (placement.showCmd != SW_SHOWNORMAL)
		{
			return;
		}

		RECT rc{};
		if (!::GetWindowRect(m_hWnd, &rc))
		{
			return;
		}
		const int width = static_cast<int>(rc.right - rc.left);
		const int height = static_cast<int>(rc.bottom - rc.top);
		if (width >= kStoredWindowMinWidth && height >= kStoredWindowMinHeight)
		{
			m_nWindowSizeX = width;
			m_nWindowSizeY = height;
		}
	}

	// Only the caption is shortened. Alt+Tab and accessibility keep the full filename.
	std::wstring FitDocumentTitle(HDC dc, int width) const
	{
		if (width <= 0 || (m_documentPath.empty() && m_password.empty()))
		{
			return {};
		}
		SIZE size{};
		const auto& name = m_topBarTitleText;
		const int length = static_cast<int>(name.size());
		if (::GetTextExtentPoint32W(dc, name.c_str(), length, &size) && size.cx <= width)
		{
			return name;
		}

		const auto dot = name.find_last_of(L'.');
		if (dot == std::wstring::npos || dot == 0)
		{
			return {};
		}
		const auto suffix = L"\u2026" + name.substr(dot);
		int fit = 0;
		if (!::GetTextExtentPoint32W(dc, suffix.c_str(), static_cast<int>(suffix.size()), &size) ||
			size.cx >= width || !::GetTextExtentExPointW(dc, name.c_str(), static_cast<int>(dot),
				width - size.cx, &fit, nullptr, &size) || fit <= 0)
		{
			return {};
		}
		if (IS_HIGH_SURROGATE(name[fit - 1]))
		{
			--fit;
		}
		return fit > 0 ? name.substr(0, fit) + suffix : std::wstring{};
	}

	void RefreshTopMenuLayout()
	{
		m_topMenuPopupPositions.clear();
		m_topMenuButtonRects.clear();
		m_topMenuCaptions.clear();
		m_topMenuOverflowPopupPositions.clear();
		m_topMenuOverflowCaptions.clear();
		for (RECT& rcButton : m_titleBarButtonRects)
		{
			::SetRectEmpty(&rcButton);
		}
		m_titleBarHoveredButtonIndex = -1;
		m_titleBarPressedButtonIndex = -1;
		m_topMenuHoveredIndex = -1;
		m_topMenuPressedIndex = -1;
		::SetRectEmpty(&m_topBarIconRect);
		::SetRectEmpty(&m_topBarTitleRect);

		const HMENU hMenu = GetMainMenuHandle();
		if (hMenu == nullptr || !m_hWnd)
		{
			return;
		}
		RECT rcClient{};
		::GetClientRect(m_hWnd, &rcClient);

		CClientDC dc(*this);
		const int dpiX = static_cast<int>(GetWindowDpiValue(m_hWnd));
		if (UseCustomTitleBar())
		{
			const int captionButtonWidth = GetCaptionButtonWidthForDpi(dpiX);
			int buttonRight = static_cast<int>(rcClient.right);
			for (int buttonIndex = kTitleBarButtonCount - 1; buttonIndex >= 0; --buttonIndex)
			{
				const int buttonLeft = buttonRight - captionButtonWidth;
				m_titleBarButtonRects[static_cast<size_t>(buttonIndex)] = RECT{
					buttonLeft,
					0,
					buttonRight,
					m_nTopTitleBarHeight
				};
				buttonRight = buttonLeft;
			}

		}
		const int menuTop = 0;
		const int menuBottom = UseCustomTitleBar() ? m_nTopTitleBarHeight : m_nTopMenuHeight;
		int leftPadding = MulDiv(12, dpiX, 96);
		const int rightPadding = MulDiv(12, dpiX, 96);
		const int itemPaddingX = MulDiv(10, dpiX, 96);
		const int itemSpacing = MulDiv(2, dpiX, 96);
		const int topInset = menuTop;
		const int bottomInset = MulDiv(1, dpiX, 96);

		HFONT hOldFont = reinterpret_cast<HFONT>(::SelectObject(dc, GetUiFontHandle()));

		struct TopMenuEntry
		{
			int position;
			std::wstring caption;
		};
		std::vector<TopMenuEntry> entries;

		const auto getPrimaryTopCaption = [&](const int pos) -> std::wstring
		{
			const int menuTextLength = ::GetMenuStringW(hMenu, pos, nullptr, 0, MF_BYPOSITION);
			if (menuTextLength <= 0)
			{
				return L"";
			}
			std::wstring rawCaption;
			rawCaption.resize(static_cast<size_t>(menuTextLength) + 1);
			::GetMenuStringW(hMenu, pos, rawCaption.data(), menuTextLength + 1, MF_BYPOSITION);
			rawCaption.resize(static_cast<size_t>(menuTextLength));
			return BuildToolbarCaption(rawCaption);
		};

		const int itemCount = ::GetMenuItemCount(hMenu);
		for (int pos = 0; pos < itemCount; ++pos)
		{
			HMENU hSubMenu = ::GetSubMenu(hMenu, pos);
			if (hSubMenu == nullptr)
			{
				continue;
			}

			const bool hasEncryptionItems =
				::GetMenuState(hSubMenu, ID_ENCRYPTION_SCRYPT, MF_BYCOMMAND) != static_cast<UINT>(-1) ||
				::GetMenuState(hSubMenu, ID_ENCRYPTION_PBKDF2, MF_BYCOMMAND) != static_cast<UINT>(-1);

			std::wstring caption;
			if (hasEncryptionItems)
			{
				caption = GetEncryptionMenuCaption();
			}
			else
			{
				// Keep the primary Notepad-like menu row: File/Edit/View/Help plus Encryption.
				if (pos > 3)
				{
					continue;
				}
				caption = getPrimaryTopCaption(pos);
			}

			if (caption.empty())
			{
				continue;
			}

			entries.push_back(TopMenuEntry{ pos, caption });
		}

		struct MeasuredMenuEntry
		{
			int position;
			std::wstring caption;
			int width;
		};

		std::vector<MeasuredMenuEntry> measuredEntries;
		measuredEntries.reserve(entries.size());
		for (const TopMenuEntry& entry : entries)
		{
			const std::wstring& caption = entry.caption;
			SIZE textSize{};
			::GetTextExtentPoint32W(dc, caption.c_str(), static_cast<int>(caption.size()), &textSize);
			const int textWidth = static_cast<int>(textSize.cx);
			const int buttonWidth = (std::max)(textWidth + (itemPaddingX * 2), MulDiv(36, dpiX, 96));
			measuredEntries.push_back(MeasuredMenuEntry{ entry.position, caption, buttonWidth });
		}

		const std::wstring overflowCaption = L"\u2026";
		SIZE overflowSize{};
		::GetTextExtentPoint32W(dc, overflowCaption.c_str(), static_cast<int>(overflowCaption.size()), &overflowSize);
		const int overflowTextWidth = static_cast<int>(overflowSize.cx);
		const int overflowWidth = (std::max)(overflowTextWidth + (itemPaddingX * 2), MulDiv(36, dpiX, 96));

		int menuRight = static_cast<int>(rcClient.right) - rightPadding;
		if (UseCustomTitleBar())
		{
			menuRight = m_titleBarButtonRects[kTitleBarButtonMinimize].left - rightPadding;
		}
		const int gap = MulDiv(8, dpiX, 96);
		const int iconSize = MulDiv(18, dpiX, 96);
		const int titleLeft = m_editorBaseMarginPx + iconSize + gap;
		int fullWidth = 0;
		for (const auto& entry : measuredEntries)
		{
			fullWidth += entry.width + (fullWidth > 0 ? itemSpacing : 0);
		}
		if (menuRight >= titleLeft + 3 * gap + overflowWidth)
		{
			m_topBarIconRect = { m_editorBaseMarginPx, 0, m_editorBaseMarginPx + iconSize, menuBottom };
			const int titleLimit = (std::min)(MulDiv(152, dpiX, 96), menuRight - titleLeft - fullWidth - 4 * gap);
			m_displayTitle = FitDocumentTitle(dc, titleLimit);
			int titleEnd = m_topBarIconRect.right;
			if (!m_displayTitle.empty())
			{
				SIZE size{};
				::GetTextExtentPoint32W(dc, m_displayTitle.c_str(), static_cast<int>(m_displayTitle.size()), &size);
				titleEnd = titleLeft + size.cx;
				m_topBarTitleRect = { titleLeft, 0, titleEnd, menuBottom };
			}
			leftPadding = titleEnd + 4 * gap;
		}

		const int availableWidth = menuRight - leftPadding;
		if (availableWidth > 0 && !measuredEntries.empty())
		{
			int visibleCount = static_cast<int>(measuredEntries.size());
			bool useOverflow = false;
			if (fullWidth > availableWidth)
			{
				visibleCount = 0;
				for (size_t i = 0; i < measuredEntries.size(); ++i)
				{
					int candidateWidth = 0;
					for (size_t j = 0; j <= i; ++j)
					{
						if (j > 0)
						{
							candidateWidth += itemSpacing;
						}
						candidateWidth += measuredEntries[j].width;
					}
					const bool hasHiddenItems = (i + 1) < measuredEntries.size();
					if (hasHiddenItems)
					{
						if (candidateWidth > 0)
						{
							candidateWidth += itemSpacing;
						}
						candidateWidth += overflowWidth;
					}
					if (candidateWidth > availableWidth)
					{
						break;
					}
					visibleCount = static_cast<int>(i + 1);
				}
				useOverflow = visibleCount < static_cast<int>(measuredEntries.size());
				if (visibleCount == 0 && overflowWidth > availableWidth)
				{
					useOverflow = false;
				}
			}

			int x = leftPadding;
			for (int i = 0; i < visibleCount; ++i)
			{
				const auto& measuredEntry = measuredEntries[static_cast<size_t>(i)];
				RECT buttonRect{
					x,
					topInset,
					x + measuredEntry.width,
					menuBottom - bottomInset
				};
				m_topMenuPopupPositions.push_back(measuredEntry.position);
				m_topMenuButtonRects.push_back(buttonRect);
				m_topMenuCaptions.push_back(measuredEntry.caption);
				x = buttonRect.right + itemSpacing;
			}

			if (useOverflow)
			{
				RECT overflowRect{
					x,
					topInset,
					x + overflowWidth,
					menuBottom - bottomInset
				};
				m_topMenuPopupPositions.push_back(kTopMenuOverflowMarker);
				m_topMenuButtonRects.push_back(overflowRect);
				m_topMenuCaptions.push_back(overflowCaption);

				for (size_t i = static_cast<size_t>(visibleCount); i < measuredEntries.size(); ++i)
				{
					m_topMenuOverflowPopupPositions.push_back(measuredEntries[i].position);
					m_topMenuOverflowCaptions.push_back(measuredEntries[i].caption);
				}
			}
		}

		::SelectObject(dc, hOldFont);
	}

	static std::wstring BuildToolbarCaption(const std::wstring& sourceText)
	{
		std::wstring caption = sourceText;
		caption.erase(std::remove(caption.begin(), caption.end(), L'&'), caption.end());
		const size_t tabPos = caption.find(L'\t');
		if (tabPos != std::wstring::npos)
		{
			caption = caption.substr(0, tabPos);
		}
		while (!caption.empty() && std::iswspace(caption.back()))
		{
			caption.pop_back();
		}
		return caption;
	}

	bool IsFindPanelControl(const HWND hWndChild) const
	{
		return
			hWndChild == m_hFindPanelBackgroundHost ||
			hWndChild == m_hFindPanelToggleButton ||
			hWndChild == m_hFindPanelFindEdit ||
			hWndChild == m_hFindPanelFindNextButton ||
			hWndChild == m_hFindPanelFindPrevButton ||
			hWndChild == m_hFindPanelOptionsButton ||
			hWndChild == m_hFindPanelCloseButton ||
			hWndChild == m_hFindPanelReplaceEdit ||
			hWndChild == m_hFindPanelReplaceButton ||
			hWndChild == m_hFindPanelReplaceAllButton ||
			hWndChild == m_hFindPanelStatusLabel ||
			hWndChild == m_hFindPanelOptionsPopup ||
			hWndChild == m_hFindPanelOptionMatchCaseButton ||
			hWndChild == m_hFindPanelOptionWrapButton;
	}

	bool IsFindPanelOptionsPopupMessageTarget(const HWND hWndChild) const
	{
		return
			hWndChild == m_hFindPanelOptionsPopup ||
			hWndChild == m_hFindPanelOptionMatchCaseButton ||
			hWndChild == m_hFindPanelOptionWrapButton;
	}

	bool IsScreenPointInWindow(const HWND hWnd, const POINT ptScreen) const
	{
		if (hWnd == nullptr || !::IsWindow(hWnd) || !::IsWindowVisible(hWnd))
		{
			return false;
		}

		RECT rcWindow{};
		if (!::GetWindowRect(hWnd, &rcWindow))
		{
			return false;
		}

		return ::PtInRect(&rcWindow, ptScreen) != FALSE;
	}

	template <typename PaintFn>
	void PaintWindowBuffered(HWND hWnd, HDC hdcTarget, PaintFn&& paintFn) const
	{
		if (hWnd == nullptr || hdcTarget == nullptr)
		{
			return;
		}

		RECT rcClient{};
		::GetClientRect(hWnd, &rcClient);
		const int width = rcClient.right - rcClient.left;
		const int height = rcClient.bottom - rcClient.top;
		if (width <= 0 || height <= 0)
		{
			return;
		}

		HDC hdcMem = ::CreateCompatibleDC(hdcTarget);
		HBITMAP hbmMem = nullptr;
		HGDIOBJ hOldBitmap = nullptr;
		bool didBufferedPaint = false;

		if (hdcMem != nullptr)
		{
			hbmMem = ::CreateCompatibleBitmap(hdcTarget, width, height);
			if (hbmMem != nullptr)
			{
				hOldBitmap = ::SelectObject(hdcMem, hbmMem);
				paintFn(hdcMem);
				::BitBlt(hdcTarget, 0, 0, width, height, hdcMem, 0, 0, SRCCOPY);
				didBufferedPaint = true;
			}
		}

		if (!didBufferedPaint)
		{
			paintFn(hdcTarget);
		}

		if (hOldBitmap != nullptr)
		{
			::SelectObject(hdcMem, hOldBitmap);
		}
		if (hbmMem != nullptr)
		{
			::DeleteObject(hbmMem);
		}
		if (hdcMem != nullptr)
		{
			::DeleteDC(hdcMem);
		}
	}

	static LRESULT CALLBACK FindPanelButtonSubclassProc(
		HWND hWnd,
		UINT uMsg,
		WPARAM wParam,
		LPARAM lParam,
		UINT_PTR /*uIdSubclass*/,
		DWORD_PTR dwRefData)
	{
		auto* self = reinterpret_cast<CMainFrame*>(dwRefData);
		if (self != nullptr)
		{
			switch (uMsg)
			{
			case WM_ERASEBKGND:
				return TRUE;
			case WM_LBUTTONDOWN:
			case WM_LBUTTONDBLCLK:
				self->m_findKeyboardFocus = false;
				[[fallthrough]];
			case WM_MOUSEMOVE:
			{
				// Captured buttons receive mouse moves even outside their bounds.
				RECT bounds{};
				::GetClientRect(hWnd, &bounds);
				const POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
				if (::PtInRect(&bounds, pt) && ::IsWindowEnabled(hWnd))
				{
					if (self->m_hHotFindPanelButton != hWnd)
					{
						self->UpdateHotFindPanelButton(hWnd);
						TRACKMOUSEEVENT track{ sizeof(track), TME_LEAVE, hWnd, 0 };
						::TrackMouseEvent(&track);
					}
				}
				else if (self->m_hHotFindPanelButton == hWnd)
					self->UpdateHotFindPanelButton(nullptr);
				break;
			}
			case WM_CAPTURECHANGED:
				// Normal release keeps hover until the pointer leaves the button.
				if (!lParam) break;
				[[fallthrough]];
			case WM_ENABLE:
			case WM_SHOWWINDOW:
				if (wParam) break;
				[[fallthrough]];
			case WM_MOUSELEAVE:
			case WM_CANCELMODE:
				if (self->m_hHotFindPanelButton == hWnd) self->UpdateHotFindPanelButton(nullptr);
				break;
			case WM_NCDESTROY:
				if (self->m_hHotFindPanelButton == hWnd) self->m_hHotFindPanelButton = nullptr;
				::RemoveWindowSubclass(hWnd, FindPanelButtonSubclassProc, 0);
				break;
			default:
				break;
			}
		}

		return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
	}

	void UpdateHotFindPanelButton(HWND hWndHot)
	{
		if (hWndHot != nullptr && !::IsWindow(hWndHot))
		{
			hWndHot = nullptr;
		}

		if (m_hHotFindPanelButton == hWndHot)
		{
			return;
		}

		const HWND hOldHot = m_hHotFindPanelButton;
		m_hHotFindPanelButton = hWndHot;
		if (hOldHot != nullptr && ::IsWindow(hOldHot))
		{
			::InvalidateRect(hOldHot, nullptr, FALSE);
		}
		if (m_hHotFindPanelButton != nullptr && ::IsWindow(m_hHotFindPanelButton))
		{
			::InvalidateRect(m_hHotFindPanelButton, nullptr, FALSE);
		}
	}

	void SubclassFindPanelButton(HWND hWndButton)
	{
		if (hWndButton == nullptr || !::IsWindow(hWndButton))
		{
			return;
		}

		::SetWindowSubclass(
			hWndButton,
			FindPanelButtonSubclassProc,
			0,
			reinterpret_cast<DWORD_PTR>(this));
	}

	static LRESULT CALLBACK FindPanelOptionsPopupSubclassProc(
		HWND hWnd,
		UINT uMsg,
		WPARAM wParam,
		LPARAM lParam,
		UINT_PTR /*uIdSubclass*/,
		DWORD_PTR dwRefData)
	{
		auto* self = reinterpret_cast<CMainFrame*>(dwRefData);
		if (self != nullptr)
		{
			switch (uMsg)
			{
			case WM_ERASEBKGND:
				return TRUE;
			case WM_PAINT:
			{
				PAINTSTRUCT ps{};
				HDC hdc = ::BeginPaint(hWnd, &ps);
				self->PaintWindowBuffered(
					hWnd,
					hdc,
					[&](HDC hdcPaint)
					{
						self->DrawFindPanelOptionsPopupBackground(hWnd, hdcPaint);
					});
				::EndPaint(hWnd, &ps);
				return 0;
			}
			case WM_COMMAND:
			case WM_DRAWITEM:
				if (self->m_hWnd != nullptr && ::IsWindow(self->m_hWnd))
				{
					return ::SendMessageW(self->m_hWnd, uMsg, wParam, lParam);
				}
				return 0;
			case WM_NCDESTROY:
				::RemoveWindowSubclass(hWnd, FindPanelOptionsPopupSubclassProc, 0);
				break;
			default:
				break;
			}
		}

		return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
	}

	void SubclassFindPanelOptionsPopup(HWND hWndPopup)
	{
		if (hWndPopup == nullptr || !::IsWindow(hWndPopup))
		{
			return;
		}

		::SetWindowSubclass(
			hWndPopup,
			FindPanelOptionsPopupSubclassProc,
			0,
			reinterpret_cast<DWORD_PTR>(this));
	}

	static LRESULT CALLBACK FindPanelBackgroundHostSubclassProc(
		HWND hWnd,
		UINT uMsg,
		WPARAM wParam,
		LPARAM lParam,
		UINT_PTR /*uIdSubclass*/,
		DWORD_PTR dwRefData)
	{
		auto* self = reinterpret_cast<CMainFrame*>(dwRefData);
		if (self != nullptr)
		{
			switch (uMsg)
			{
			case WM_ERASEBKGND:
				return TRUE;
			case WM_PAINT:
			{
				PAINTSTRUCT ps{};
				HDC hdc = ::BeginPaint(hWnd, &ps);
				self->PaintWindowBuffered(
					hWnd,
					hdc,
					[&](HDC hdcPaint)
					{
						self->DrawFindPanelBackground(hdcPaint);
					});
				::EndPaint(hWnd, &ps);
				return 0;
			}
			case WM_COMMAND:
			case WM_DRAWITEM:
			case WM_CTLCOLOREDIT:
			case WM_CTLCOLORSTATIC:
				if (self->m_hWnd != nullptr && ::IsWindow(self->m_hWnd))
				{
					return ::SendMessageW(self->m_hWnd, uMsg, wParam, lParam);
				}
				return 0;
			case WM_NCDESTROY:
				::RemoveWindowSubclass(hWnd, FindPanelBackgroundHostSubclassProc, 0);
				break;
			default:
				break;
			}
		}

		return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
	}

	void SubclassFindPanelBackgroundHost(HWND hWndHost)
	{
		if (hWndHost == nullptr || !::IsWindow(hWndHost))
		{
			return;
		}

		::SetWindowSubclass(
			hWndHost,
			FindPanelBackgroundHostSubclassProc,
			0,
			reinterpret_cast<DWORD_PTR>(this));
	}

	static LPCWSTR GetFindPanelHostWindowClassName()
	{
		return L"LockNote2.FindPanelHostWindow";
	}

	static LPCWSTR GetFindPanelPopupWindowClassName()
	{
		return L"LockNote2.FindPanelPopupWindow";
	}

	void EnsureFindPanelWindowClassesRegistered() const
	{
		const auto ensureClass = [&](LPCWSTR className)
		{
			WNDCLASSW wc{};
			if (::GetClassInfoW(_Module.GetModuleInstance(), className, &wc))
			{
				return;
			}

			wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
			wc.lpfnWndProc = ::DefWindowProcW;
			wc.hInstance = _Module.GetModuleInstance();
			wc.hCursor = ::LoadCursor(nullptr, IDC_ARROW);
			wc.hbrBackground = nullptr;
			wc.lpszClassName = className;
			::RegisterClassW(&wc);
		};

		ensureClass(GetFindPanelHostWindowClassName());
		ensureClass(GetFindPanelPopupWindowClassName());
	}

	void AttachChromeResizeSubclassesForFindPanelControls()
	{
		const std::array<HWND, 10> findControls{
			m_hFindPanelBackgroundHost,
			m_hFindPanelToggleButton,
			m_hFindPanelFindEdit,
			m_hFindPanelFindNextButton,
			m_hFindPanelFindPrevButton,
			m_hFindPanelOptionsButton,
			m_hFindPanelCloseButton,
			m_hFindPanelReplaceEdit,
			m_hFindPanelReplaceButton,
			m_hFindPanelReplaceAllButton,
		};
		for (const HWND hWndControl : findControls)
		{
			AttachChromeResizeSubclass(hWndControl);
		}
	}

	void DetachChromeResizeSubclassesForFindPanelControls() const
	{
		const std::array<HWND, 10> findControls{
			m_hFindPanelBackgroundHost,
			m_hFindPanelToggleButton,
			m_hFindPanelFindEdit,
			m_hFindPanelFindNextButton,
			m_hFindPanelFindPrevButton,
			m_hFindPanelOptionsButton,
			m_hFindPanelCloseButton,
			m_hFindPanelReplaceEdit,
			m_hFindPanelReplaceButton,
			m_hFindPanelReplaceAllButton,
		};
		for (const HWND hWndControl : findControls)
		{
			DetachChromeResizeSubclass(hWndControl);
		}
	}

	void EnsureFindPanelTooltipCreated()
	{
		if (m_hFindPanelTooltip != nullptr || m_hWnd == nullptr)
		{
			return;
		}

		m_hFindPanelTooltip = ::CreateWindowExW(
			WS_EX_TOPMOST,
			TOOLTIPS_CLASSW,
			nullptr,
			WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
			CW_USEDEFAULT,
			CW_USEDEFAULT,
			CW_USEDEFAULT,
			CW_USEDEFAULT,
			m_hWnd,
			nullptr,
			_Module.GetModuleInstance(),
			nullptr);
		if (m_hFindPanelTooltip != nullptr)
		{
			::SetWindowPos(
				m_hFindPanelTooltip,
				HWND_TOPMOST,
				0,
				0,
				0,
				0,
				SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
			::SendMessageW(m_hFindPanelTooltip, TTM_SETMAXTIPWIDTH, 0, MulDiv(320, static_cast<int>(GetWindowDpiValue(m_hWnd)), 96));
		}
	}

	void SetFindPanelTooltip(const HWND hWndControl, const std::wstring& text)
	{
		if (hWndControl == nullptr || !::IsWindow(hWndControl) || text.empty())
		{
			return;
		}

		EnsureFindPanelTooltipCreated();
		if (m_hFindPanelTooltip == nullptr)
		{
			return;
		}

		std::wstring& storedText = m_findPanelTooltipTexts[hWndControl];
		storedText = text;

		TOOLINFOW toolInfo{};
		toolInfo.cbSize = sizeof(toolInfo);
		toolInfo.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
		toolInfo.hwnd = ::GetParent(hWndControl);
		toolInfo.uId = reinterpret_cast<UINT_PTR>(hWndControl);
		toolInfo.lpszText = const_cast<LPWSTR>(storedText.c_str());

		::SendMessageW(m_hFindPanelTooltip, TTM_DELTOOLW, 0, reinterpret_cast<LPARAM>(&toolInfo));
		::SendMessageW(m_hFindPanelTooltip, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&toolInfo));
	}

	void UpdateFindPanelTooltips()
	{
		if (m_hFindPanelTooltip != nullptr)
		{
			::SendMessageW(m_hFindPanelTooltip, TTM_SETMAXTIPWIDTH, 0, MulDiv(320, static_cast<int>(GetWindowDpiValue(m_hWnd)), 96));
		}
		SetFindPanelTooltip(m_hFindPanelFindEdit, GetFindPanelFindInputTooltip());
		SetFindPanelTooltip(m_hFindPanelReplaceEdit, GetFindPanelReplaceInputTooltip());
		SetFindPanelTooltip(m_hFindPanelToggleButton, GetFindPanelToggleTooltip());
		SetFindPanelTooltip(m_hFindPanelFindNextButton, GetFindPanelFindNextTooltip());
		SetFindPanelTooltip(m_hFindPanelFindPrevButton, GetFindPanelFindPreviousTooltip());
		SetFindPanelTooltip(m_hFindPanelOptionsButton, GetFindPanelOptionsTooltip());
		SetFindPanelTooltip(m_hFindPanelCloseButton, GetFindPanelCloseTooltip());
	}

	void EnsureFindPanelControlsCreated()
	{
		if (!m_hWnd || m_hFindPanelFindEdit != nullptr)
		{
			return;
		}

		EnsureFindPanelWindowClassesRegistered();

		const DWORD iconButtonStyle = WS_CHILD | WS_TABSTOP | BS_OWNERDRAW;
		const DWORD textButtonStyle = WS_CHILD | WS_TABSTOP | BS_OWNERDRAW;
		const DWORD editStyle = WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL;

		m_hFindPanelBackgroundHost = ::CreateWindowExW(
			WS_EX_CONTROLPARENT,
			GetFindPanelHostWindowClassName(),
			L"",
			WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
			0,
			0,
			0,
			0,
			m_hWnd,
			nullptr,
			_Module.GetModuleInstance(),
			nullptr);
		m_hFindPanelToggleButton = ::CreateWindowExW(
			0,
			L"Button",
			L"",
			iconButtonStyle,
			0,
			0,
			0,
			0,
			m_hFindPanelBackgroundHost,
			reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kFindPanelToggleButtonId)),
			_Module.GetModuleInstance(),
			nullptr);
		m_hFindPanelFindEdit = ::CreateWindowExW(
			0,
			L"Edit",
			L"",
			editStyle,
			0,
			0,
			0,
			0,
			m_hFindPanelBackgroundHost,
			reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kFindPanelFindEditId)),
			_Module.GetModuleInstance(),
			nullptr);
		m_hFindPanelFindNextButton = ::CreateWindowExW(
			0,
			L"Button",
			L"",
			iconButtonStyle,
			0,
			0,
			0,
			0,
			m_hFindPanelBackgroundHost,
			reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kFindPanelFindNextButtonId)),
			_Module.GetModuleInstance(),
			nullptr);
		m_hFindPanelFindPrevButton = ::CreateWindowExW(
			0,
			L"Button",
			L"",
			iconButtonStyle,
			0,
			0,
			0,
			0,
			m_hFindPanelBackgroundHost,
			reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kFindPanelFindPrevButtonId)),
			_Module.GetModuleInstance(),
			nullptr);
		m_hFindPanelOptionsButton = ::CreateWindowExW(
			0,
			L"Button",
			L"",
			iconButtonStyle,
			0,
			0,
			0,
			0,
			m_hFindPanelBackgroundHost,
			reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kFindPanelOptionsButtonId)),
			_Module.GetModuleInstance(),
			nullptr);
		m_hFindPanelCloseButton = ::CreateWindowExW(
			0,
			L"Button",
			L"",
			iconButtonStyle,
			0,
			0,
			0,
			0,
			m_hFindPanelBackgroundHost,
			reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kFindPanelCloseButtonId)),
			_Module.GetModuleInstance(),
			nullptr);
		m_hFindPanelReplaceEdit = ::CreateWindowExW(
			0,
			L"Edit",
			L"",
			editStyle,
			0,
			0,
			0,
			0,
			m_hFindPanelBackgroundHost,
			reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kFindPanelReplaceEditId)),
			_Module.GetModuleInstance(),
			nullptr);
		m_hFindPanelReplaceButton = ::CreateWindowExW(
			0,
			L"Button",
			L"",
			textButtonStyle,
			0,
			0,
			0,
			0,
			m_hFindPanelBackgroundHost,
			reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kFindPanelReplaceButtonId)),
			_Module.GetModuleInstance(),
			nullptr);
		m_hFindPanelReplaceAllButton = ::CreateWindowExW(
			0,
			L"Button",
			L"",
			textButtonStyle,
			0,
			0,
			0,
			0,
			m_hFindPanelBackgroundHost,
			reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kFindPanelReplaceAllButtonId)),
			_Module.GetModuleInstance(),
			nullptr);
		m_hFindPanelStatusLabel = ::CreateWindowExW(
			0,
			L"Static",
			L"",
			WS_CHILD | SS_RIGHT | SS_CENTERIMAGE,
			0,
			0,
			0,
			0,
			m_hFindPanelBackgroundHost,
			reinterpret_cast<HMENU>(static_cast<UINT_PTR>(IDC_FIND_PANEL_STATUS)),
			_Module.GetModuleInstance(),
			nullptr);
		m_hFindPanelOptionsPopup = ::CreateWindowExW(
			WS_EX_CONTROLPARENT | WS_EX_TOOLWINDOW,
			GetFindPanelPopupWindowClassName(),
			L"",
			WS_POPUP | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
			0,
			0,
			0,
			0,
			m_hWnd,
			nullptr,
			_Module.GetModuleInstance(),
			nullptr);
		m_hFindPanelOptionMatchCaseButton = ::CreateWindowExW(
			0,
			L"Button",
			L"",
			textButtonStyle | WS_VISIBLE,
			0,
			0,
			0,
			0,
			m_hFindPanelOptionsPopup,
			reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kFindPanelOptionMatchCaseButtonId)),
			_Module.GetModuleInstance(),
			nullptr);
		m_hFindPanelOptionWrapButton = ::CreateWindowExW(
			0,
			L"Button",
			L"",
			textButtonStyle | WS_VISIBLE,
			0,
			0,
			0,
			0,
			m_hFindPanelOptionsPopup,
			reinterpret_cast<HMENU>(static_cast<UINT_PTR>(kFindPanelOptionWrapButtonId)),
			_Module.GetModuleInstance(),
			nullptr);

		const std::array<HWND, 9> findButtons{
			m_hFindPanelToggleButton,
			m_hFindPanelFindNextButton,
			m_hFindPanelFindPrevButton,
			m_hFindPanelOptionsButton,
			m_hFindPanelCloseButton,
			m_hFindPanelReplaceButton,
			m_hFindPanelReplaceAllButton,
			m_hFindPanelOptionMatchCaseButton,
			m_hFindPanelOptionWrapButton
		};
		for (const HWND hWndButton : findButtons)
		{
			SubclassFindPanelButton(hWndButton);
		}
		SubclassFindPanelBackgroundHost(m_hFindPanelBackgroundHost);
		SubclassFindPanelOptionsPopup(m_hFindPanelOptionsPopup);
		AttachChromeResizeSubclassesForFindPanelControls();
	}

	void ApplyFindPanelFontsAndTexts()
	{
		EnsureFindPanelControlsCreated();
		const HFONT uiFont = (m_fontFindPanelText.m_hFont != nullptr)
			? static_cast<HFONT>(m_fontFindPanelText)
			: GetUiFontHandle();
		const HFONT iconFont = (m_fontFindPanelIcons.m_hFont != nullptr)
			? static_cast<HFONT>(m_fontFindPanelIcons)
			: GetToolbarIconFontHandle();

		const std::array<HWND, 6> textControls{
			m_hFindPanelFindEdit,
			m_hFindPanelReplaceEdit,
			m_hFindPanelReplaceButton,
			m_hFindPanelReplaceAllButton,
			m_hFindPanelOptionMatchCaseButton,
			m_hFindPanelOptionWrapButton
		};
		for (const HWND hWndControl : textControls)
		{
			if (hWndControl != nullptr && uiFont != nullptr)
			{
				::SendMessageW(hWndControl, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont), TRUE);
			}
		}

		const std::array<HWND, 5> iconControls{
			m_hFindPanelToggleButton,
			m_hFindPanelFindNextButton,
			m_hFindPanelFindPrevButton,
			m_hFindPanelOptionsButton,
			m_hFindPanelCloseButton,
		};
		for (const HWND hWndControl : iconControls)
		{
			if (hWndControl != nullptr && iconFont != nullptr)
			{
				::SendMessageW(hWndControl, WM_SETFONT, reinterpret_cast<WPARAM>(iconFont), TRUE);
			}
		}

		if (m_hFindPanelReplaceButton != nullptr)
		{
			::SetWindowTextW(m_hFindPanelReplaceButton, GetFindPanelReplaceCaption().c_str());
		}
		if (m_hFindPanelReplaceAllButton != nullptr)
		{
			::SetWindowTextW(m_hFindPanelReplaceAllButton, GetFindPanelReplaceAllCaption().c_str());
		}
		if (m_hFindPanelOptionMatchCaseButton != nullptr)
		{
			::SetWindowTextW(m_hFindPanelOptionMatchCaseButton, GetFindPanelMatchCaseCaption().c_str());
		}
		if (m_hFindPanelOptionWrapButton != nullptr)
		{
			::SetWindowTextW(m_hFindPanelOptionWrapButton, GetFindPanelWrapCaption().c_str());
		}

		const int inputMargin = MulDiv(8, static_cast<int>(GetWindowDpiValue(m_hWnd)), 96);
		if (m_hFindPanelFindEdit != nullptr)
		{
			const std::wstring cue = GetFindPanelFindCueText();
			::SendMessageW(m_hFindPanelFindEdit, EM_SETCUEBANNER, 0, reinterpret_cast<LPARAM>(m_isDarkThemeApplied ? L"" : cue.c_str()));
			::SendMessageW(m_hFindPanelFindEdit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(inputMargin, inputMargin));
		}
		if (m_hFindPanelReplaceEdit != nullptr)
		{
			const std::wstring cue = GetFindPanelReplaceCueText();
			::SendMessageW(m_hFindPanelReplaceEdit, EM_SETCUEBANNER, 0, reinterpret_cast<LPARAM>(m_isDarkThemeApplied ? L"" : cue.c_str()));
			::SendMessageW(m_hFindPanelReplaceEdit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(inputMargin, inputMargin));
		}

		if (m_hFindPanelToggleButton != nullptr)
		{
			::SetWindowTextW(m_hFindPanelToggleButton, GetFindPanelToggleTooltip().c_str());
		}
		if (m_hFindPanelFindNextButton != nullptr)
		{
			::SetWindowTextW(m_hFindPanelFindNextButton, GetFindPanelFindNextTooltip().c_str());
		}
		if (m_hFindPanelFindPrevButton != nullptr)
		{
			::SetWindowTextW(m_hFindPanelFindPrevButton, GetFindPanelFindPreviousTooltip().c_str());
		}
		if (m_hFindPanelOptionsButton != nullptr)
		{
			::SetWindowTextW(m_hFindPanelOptionsButton, GetFindPanelOptionsTooltip().c_str());
		}
		if (m_hFindPanelCloseButton != nullptr)
		{
			::SetWindowTextW(m_hFindPanelCloseButton, GetFindPanelCloseTooltip().c_str());
		}
		if (m_hFindPanelStatusLabel != nullptr)
		{
			::SendMessageW(m_hFindPanelStatusLabel, WM_SETFONT, reinterpret_cast<WPARAM>(GetUiFontHandle()), TRUE);
			UpdateFindPanelMatchStatusLabel();
		}
		UpdateFindPanelTooltips();
	}

	void UpdateFindPanelButtonsEnabledState()
	{
		const bool enabled = m_findPanelMatchCount > 0;
		for (HWND button : { m_hFindPanelFindNextButton, m_hFindPanelFindPrevButton,
			m_hFindPanelReplaceButton, m_hFindPanelReplaceAllButton })
		{
			if (!button || (::IsWindowEnabled(button) != FALSE) == enabled) continue;
			if (!enabled && ::GetFocus() == button) FocusFindPanelEdit(false);
			::EnableWindow(button, enabled);
		}
	}

	int GetFindPanelOptionsPopupWidthForDpi(const int dpiX) const
	{
		int maxTextWidth = 0;
		const HFONT popupFont = (m_fontFindPanelText.m_hFont != nullptr)
			? static_cast<HFONT>(m_fontFindPanelText)
			: GetUiFontHandle();
		HDC hdc = (m_hWnd != nullptr && ::IsWindow(m_hWnd)) ? ::GetDC(m_hWnd) : nullptr;
		if (hdc != nullptr)
		{
			HFONT hOldFont = nullptr;
			if (popupFont != nullptr)
			{
				hOldFont = reinterpret_cast<HFONT>(::SelectObject(hdc, popupFont));
			}

			const std::array<std::wstring, 2> popupCaptions{
				GetFindPanelMatchCaseCaption(),
				GetFindPanelWrapCaption()
			};
			for (const std::wstring& caption : popupCaptions)
			{
				SIZE textSize{};
				if (::GetTextExtentPoint32W(hdc, caption.c_str(), static_cast<int>(caption.size()), &textSize))
				{
					maxTextWidth = (std::max)(maxTextWidth, static_cast<int>(textSize.cx));
				}
			}

			if (hOldFont != nullptr)
			{
				::SelectObject(hdc, hOldFont);
			}
			::ReleaseDC(m_hWnd, hdc);
		}

		const int horizontalPadding = MulDiv(46, dpiX, 96);
		return (std::max)(MulDiv(210, dpiX, 96), maxTextWidth + horizontalPadding);
	}

	void UpdateFindPanelVisibility()
	{
		EnsureFindPanelControlsCreated();
		const auto setVisible = [](HWND hWndControl, const bool visible)
		{
			if (hWndControl != nullptr)
			{
				const bool isVisible = (::GetWindowLongPtrW(hWndControl, GWL_STYLE) & WS_VISIBLE) != 0;
				if (isVisible != visible)
				{
					::ShowWindow(hWndControl, visible ? SW_SHOWNA : SW_HIDE);
				}
			}
		};

		const bool showFindRow = m_isFindPanelVisible;
		if (!showFindRow)
		{
			m_isFindPanelOptionsPopupVisible = false;
		}
		setVisible(m_hFindPanelBackgroundHost, showFindRow);
		setVisible(m_hFindPanelToggleButton, showFindRow);
		setVisible(m_hFindPanelFindEdit, showFindRow);
		setVisible(m_hFindPanelFindNextButton, showFindRow);
		setVisible(m_hFindPanelFindPrevButton, showFindRow);
		setVisible(m_hFindPanelOptionsButton, showFindRow);
		setVisible(m_hFindPanelCloseButton, showFindRow);
		setVisible(m_hFindPanelStatusLabel, showFindRow);

		const bool showReplaceRow = showFindRow && m_isReplacePanelVisible;
		setVisible(m_hFindPanelReplaceEdit, showReplaceRow);
		setVisible(m_hFindPanelReplaceButton, showReplaceRow);
		setVisible(m_hFindPanelReplaceAllButton, showReplaceRow);
		// Size both rows and the clipping region before showing the floating window.
		if (!m_isFindPanelOptionsPopupVisible)
			setVisible(m_hFindPanelOptionsPopup, false);

		if (m_hHotFindPanelButton != nullptr && !::IsWindowVisible(m_hHotFindPanelButton))
		{
			UpdateHotFindPanelButton(nullptr);
		}

		ApplyFindPanelFontsAndTexts();
		UpdateFindPanelButtonsEnabledState();
	}

	int GetFindPanelAreaHeightForDpi(const int dpiY) const
	{
		if (!m_isFindPanelVisible)
		{
			return 0;
		}

		const int rowHeight = MulDiv(34, dpiY, 96);
		const int padding = MulDiv(8, dpiY, 96);
		return padding + rowHeight + (m_isReplacePanelVisible ? padding + rowHeight : 0) + padding;
	}

	void LayoutFindPanelControls(const RECT& rcClient, const int dpiX, const int dpiY)
	{
		const RECT previousPanelRect = m_findPanelRect;
		const RECT previousPopupRect = m_findPanelOptionsPopupRect;
		RECT previousAreaRect{};
		if (!::IsRectEmpty(&previousPanelRect))
		{
			const int previousAreaBottom = previousPanelRect.bottom + MulDiv(4, dpiY, 96);
			previousAreaRect = RECT{
				rcClient.left,
				m_nTopBarHeight,
				rcClient.right,
				(std::max)(m_nTopBarHeight, previousAreaBottom)
			};
		}

		UpdateFindPanelVisibility();
		if (!m_isFindPanelVisible)
		{
			::SetRectEmpty(&m_findPanelRect);
			::SetRectEmpty(&m_findPanelFindEditFrameRect);
			::SetRectEmpty(&m_findPanelReplaceEditFrameRect);
			::SetRectEmpty(&m_findPanelOptionsPopupRect);
			if (!::IsRectEmpty(&previousAreaRect))
			{
				::InvalidateRect(m_hWnd, &previousAreaRect, FALSE);
			}
			if (!::IsRectEmpty(&previousPopupRect))
			{
				::InvalidateRect(m_hWnd, &previousPopupRect, FALSE);
			}
			return;
		}

		const int clientWidth = rcClient.right - rcClient.left;
		const int areaTop = m_nTopBarHeight + m_formatHeight;
		const int areaHeight = GetFindPanelAreaHeightForDpi(dpiY);
		const int panelWidth = clientWidth;
		m_findPanelRect = { 0, areaTop, panelWidth, areaTop + areaHeight };
		const int innerPadding = MulDiv(12, dpiX, 96);
		const int rowHeight = MulDiv(34, dpiY, 96);
		const int rowSpacing = MulDiv(8, dpiY, 96);
		const int rowTop = rowSpacing;
		const int iconButtonWidth = rowHeight;
		const int iconGap = MulDiv(8, dpiX, 96);
		const int editToIconsGap = MulDiv(14, dpiX, 96);

		const int rightClusterWidth = (iconButtonWidth * 4) + (iconGap * 3);
		const int rightClusterLeft = panelWidth - innerPadding - rightClusterWidth;
		const int toggleLeft = innerPadding;
		const int toggleRight = toggleLeft + iconButtonWidth;
		const int findEditLeft = toggleRight + iconGap;
		const int findEditRight = rightClusterLeft - editToIconsGap;
		const int minEditWidth = MulDiv(72, dpiX, 96);
		const int safeFindEditRight = (std::max)(findEditLeft + minEditWidth, findEditRight);

		auto moveControl = [](HWND hWndControl, int left, int top, int width, int height)
		{
			if (hWndControl != nullptr)
			{
				::SetWindowPos(
					hWndControl,
					nullptr,
					left,
					top,
					(std::max)(1, width),
					(std::max)(1, height),
					SWP_NOZORDER | SWP_NOACTIVATE);
			}
		};

		moveControl(
			m_hFindPanelBackgroundHost,
			m_findPanelRect.left,
			m_findPanelRect.top,
			m_findPanelRect.right - m_findPanelRect.left,
			m_findPanelRect.bottom - m_findPanelRect.top);
		if (m_hFindPanelBackgroundHost != nullptr)
		{
			::SetWindowPos(m_hFindPanelBackgroundHost, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
		}

		moveControl(m_hFindPanelToggleButton, toggleLeft, rowTop, iconButtonWidth, rowHeight);
		m_findPanelFindEditFrameRect = RECT{ findEditLeft, rowTop, safeFindEditRight, rowTop + rowHeight };
		const int editInsetX = (std::max)(1, MulDiv(2, dpiX, 96));
		const int editInsetTop = (std::max)(1, MulDiv(6, dpiY, 96));
		const int editInsetBottom = (std::max)(1, MulDiv(4, dpiY, 96));
		const int statusWidth = (std::min)(MulDiv(146, dpiX, 96), (safeFindEditRight - findEditLeft) / 2);
		const int statusLeft = safeFindEditRight - statusWidth - MulDiv(10, dpiX, 96);
		moveControl(
			m_hFindPanelFindEdit,
			m_findPanelFindEditFrameRect.left + editInsetX,
			m_findPanelFindEditFrameRect.top + editInsetTop,
			statusLeft - m_findPanelFindEditFrameRect.left - editInsetX,
			(m_findPanelFindEditFrameRect.bottom - m_findPanelFindEditFrameRect.top) - editInsetTop - editInsetBottom);
		moveControl(m_hFindPanelFindNextButton, rightClusterLeft, rowTop, iconButtonWidth, rowHeight);
		moveControl(m_hFindPanelFindPrevButton, rightClusterLeft + iconButtonWidth + iconGap, rowTop, iconButtonWidth, rowHeight);
		moveControl(m_hFindPanelOptionsButton, rightClusterLeft + (iconButtonWidth + iconGap) * 2, rowTop, iconButtonWidth, rowHeight);
		moveControl(m_hFindPanelCloseButton, rightClusterLeft + (iconButtonWidth + iconGap) * 3, rowTop, iconButtonWidth, rowHeight);
		const RECT optionsButtonRect{
			m_findPanelRect.left + rightClusterLeft + (iconButtonWidth + iconGap) * 2,
			m_findPanelRect.top + rowTop,
			m_findPanelRect.left + rightClusterLeft + (iconButtonWidth + iconGap) * 2 + iconButtonWidth,
			m_findPanelRect.top + rowTop + rowHeight
		};

		moveControl(m_hFindPanelStatusLabel, statusLeft, rowTop + editInsetTop,
			statusWidth, rowHeight - editInsetTop - editInsetBottom);

		if (m_isReplacePanelVisible)
		{
			const int replaceTop = rowTop + rowHeight + rowSpacing;
			const int replaceButtonWidth = MulDiv(132, dpiX, 96);
			const int replaceAllButtonWidth = MulDiv(152, dpiX, 96);
			const int replaceButtonsTotal = replaceButtonWidth + iconGap + replaceAllButtonWidth;
			const int replaceEditRight = panelWidth - innerPadding - replaceButtonsTotal - iconGap;
			const int replaceEditLeft = findEditLeft;
			const int safeReplaceEditRight = (std::max)(replaceEditLeft + minEditWidth, replaceEditRight);
			m_findPanelReplaceEditFrameRect = RECT{ replaceEditLeft, replaceTop, safeReplaceEditRight, replaceTop + rowHeight };
			moveControl(
				m_hFindPanelReplaceEdit,
				m_findPanelReplaceEditFrameRect.left + editInsetX,
				m_findPanelReplaceEditFrameRect.top + editInsetTop,
				(m_findPanelReplaceEditFrameRect.right - m_findPanelReplaceEditFrameRect.left) - (editInsetX * 2),
				(m_findPanelReplaceEditFrameRect.bottom - m_findPanelReplaceEditFrameRect.top) - editInsetTop - editInsetBottom);
			moveControl(m_hFindPanelReplaceButton, safeReplaceEditRight + iconGap, replaceTop, replaceButtonWidth, rowHeight);
			moveControl(m_hFindPanelReplaceAllButton, safeReplaceEditRight + iconGap + replaceButtonWidth + iconGap, replaceTop, replaceAllButtonWidth, rowHeight);
		}
		else
		{
			::SetRectEmpty(&m_findPanelReplaceEditFrameRect);
		}

		if (m_isFindPanelOptionsPopupVisible &&
			m_hFindPanelOptionsPopup != nullptr &&
			m_hFindPanelOptionMatchCaseButton != nullptr &&
			m_hFindPanelOptionWrapButton != nullptr)
		{
			const int popupPaddingX = MulDiv(8, dpiX, 96);
			const int popupPaddingY = MulDiv(6, dpiY, 96);
			const int popupRowHeight = MulDiv(34, dpiY, 96);
			const int popupWidth = GetFindPanelOptionsPopupWidthForDpi(dpiX);
			const int popupHeight = (popupPaddingY * 2) + (popupRowHeight * 2);
			const int popupOverlap = MulDiv(10, dpiY, 96);
			int popupTop = optionsButtonRect.top - popupHeight + popupOverlap;
			popupTop = (std::max)(MulDiv(20, dpiY, 96), popupTop);
			const int popupRight = optionsButtonRect.right + MulDiv(6, dpiX, 96);
			int popupLeft = popupRight - popupWidth;
			popupLeft = (std::max)(MulDiv(8, dpiX, 96), popupLeft);
			if (popupLeft + popupWidth > rcClient.right - MulDiv(10, dpiX, 96))
			{
				const int maxPopupLeft = static_cast<int>(rcClient.right) - popupWidth - MulDiv(10, dpiX, 96);
				popupLeft = (std::max)(MulDiv(8, dpiX, 96), maxPopupLeft);
			}

			m_findPanelOptionsPopupRect = RECT{
				popupLeft,
				popupTop,
				popupLeft + popupWidth,
				popupTop + popupHeight
			};
			POINT popupScreenOrigin{
				m_findPanelOptionsPopupRect.left,
				m_findPanelOptionsPopupRect.top
			};
			::ClientToScreen(m_hWnd, &popupScreenOrigin);
			::SetWindowPos(
				m_hFindPanelOptionsPopup,
				HWND_TOP,
				popupScreenOrigin.x,
				popupScreenOrigin.y,
				popupWidth,
				popupHeight,
				SWP_NOACTIVATE | SWP_NOZORDER);
			moveControl(
				m_hFindPanelOptionMatchCaseButton,
				popupPaddingX,
				popupPaddingY,
				popupWidth - (popupPaddingX * 2),
				popupRowHeight);
			moveControl(
				m_hFindPanelOptionWrapButton,
				popupPaddingX,
				popupPaddingY + popupRowHeight,
				popupWidth - (popupPaddingX * 2),
				popupRowHeight);

			const int popupRadius = (std::max)(MulDiv(12, dpiX, 96), 8);
			HRGN hPopupRegion = ::CreateRoundRectRgn(0, 0, popupWidth + 1, popupHeight + 1, popupRadius, popupRadius);
			if (hPopupRegion && !::SetWindowRgn(m_hFindPanelOptionsPopup, hPopupRegion, TRUE))
			{
				::DeleteObject(hPopupRegion);
			}

			::SetWindowPos(m_hFindPanelOptionsPopup, HWND_TOP, 0, 0, 0, 0,
				SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
		}
		else
		{
			::SetRectEmpty(&m_findPanelOptionsPopupRect);
		}

		UpdateFindPanelButtonsEnabledState();
		const RECT currentAreaRect{
			rcClient.left,
			m_nTopBarHeight,
			rcClient.right,
			m_nTopBarHeight + areaHeight
		};
		RECT invalidateRect = currentAreaRect;
		if (!::IsRectEmpty(&previousAreaRect))
		{
			::UnionRect(&invalidateRect, &previousAreaRect, &currentAreaRect);
		}
		if (!::IsRectEmpty(&previousPopupRect))
		{
			::UnionRect(&invalidateRect, &invalidateRect, &previousPopupRect);
		}
		if (!::IsRectEmpty(&m_findPanelOptionsPopupRect))
		{
			::UnionRect(&invalidateRect, &invalidateRect, &m_findPanelOptionsPopupRect);
		}
		::InvalidateRect(m_hWnd, &invalidateRect, FALSE);
	}

	void RefreshEditorTools()
	{
		if (!m_view.m_hWnd || !m_fontToolbarIcons.m_hFont) return;
		m_formatBar.Initialize(*this, m_view, m_isDarkThemeApplied, m_fontToolbarIcons, false);
		m_editorMenu.Initialize(*this, m_view, m_isDarkThemeApplied, m_fontToolbarIcons, true);
		LayoutMainControls();
	}

	void LayoutMainControls()
	{
		if (!m_hWnd || !m_view.m_hWnd)
		{
			return;
		}

		RECT rcClient{};
		::GetClientRect(m_hWnd, &rcClient);
		const int clientWidth = static_cast<int>(rcClient.right - rcClient.left);
		const int clientHeight = static_cast<int>(rcClient.bottom - rcClient.top);
		const int dpiX = static_cast<int>(GetWindowDpiValue(m_hWnd));
		const int dpiY = dpiX;

		int statusHeight = 0;
		if (m_hWndStatusBar)
		{
			if (!::IsWindowVisible(m_hWndStatusBar)) ::ShowWindow(m_hWndStatusBar, SW_SHOWNOACTIVATE);
			::SendMessage(m_hWndStatusBar, WM_SIZE, 0, 0);
			RECT rcStatus{};
			::GetWindowRect(m_hWndStatusBar, &rcStatus);
			::MapWindowPoints(nullptr, m_hWnd, reinterpret_cast<LPPOINT>(&rcStatus), 2);
			statusHeight = rcStatus.bottom - rcStatus.top;

			const int statusLeft = 0;
			const int statusWidth = (std::max)(0, clientWidth);
			const int statusTop = (std::max)(0, clientHeight - statusHeight);
			::SetWindowPos(
				m_hWndStatusBar,
				nullptr,
				statusLeft,
				statusTop,
				statusWidth,
				statusHeight,
				SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);

			RECT rcStatusClient{};
			::GetClientRect(m_hWndStatusBar, &rcStatusClient);
			if (rcStatusClient.right > 0)
			{
				const int profileWidth = (std::min)(clientWidth * 2 / 5, MulDiv(224, dpiX, 96));
				int rightEdges[kStatusBarParts]{ clientWidth - profileWidth, -1 };
				::SendMessageW(m_hWndStatusBar, SB_SETPARTS, kStatusBarParts, reinterpret_cast<LPARAM>(rightEdges));
			}
		}

		m_editorMenu.Dismiss();
		m_formatHeight = m_formatBar.LayoutBar(m_nTopBarHeight, clientWidth, m_showFormatBar);
		m_formatBar.SetHistory(!m_undo.empty(), !m_redo.empty());
		LayoutFindPanelControls(rcClient, dpiX, dpiY);
		const int editTop = m_nTopBarHeight + m_formatHeight + GetFindPanelAreaHeightForDpi(dpiY) + m_editorBaseMarginPx;
		const int editLeft = 0;
		const int editRight = clientWidth;
		const int editBottom = clientHeight - statusHeight;
		const int editWidth = (std::max)(0, editRight - editLeft);
		const int editHeight = (std::max)(0, editBottom - editTop);
		::MoveWindow(m_view, editLeft, editTop, editWidth, editHeight, FALSE);
		m_view.Invalidate();
		RefreshTopMenuLayout();
		InvalidateTopBar();
	}

	bool IsFindPanelButtonControlId(const UINT controlId) const
	{
		switch (controlId)
		{
		case kFindPanelToggleButtonId:
		case kFindPanelFindNextButtonId:
		case kFindPanelFindPrevButtonId:
		case kFindPanelOptionsButtonId:
		case kFindPanelCloseButtonId:
		case kFindPanelReplaceButtonId:
		case kFindPanelReplaceAllButtonId:
		case kFindPanelOptionMatchCaseButtonId:
		case kFindPanelOptionWrapButtonId:
			return true;
		default:
			return false;
		}
	}

	bool IsFindPanelPopupOptionButtonControlId(const UINT controlId) const
	{
		return controlId == kFindPanelOptionMatchCaseButtonId || controlId == kFindPanelOptionWrapButtonId;
	}

	bool IsFindPanelPopupOptionChecked(const UINT controlId) const
	{
		if (controlId == kFindPanelOptionMatchCaseButtonId)
		{
			return (m_dwSearchFlags & FR_MATCHCASE) != 0;
		}
		if (controlId == kFindPanelOptionWrapButtonId)
		{
			return m_isFindWrapEnabled;
		}
		return false;
	}

	std::wstring GetFindPanelIconGlyph(const UINT controlId) const
	{
		switch (controlId)
		{
		case kFindPanelToggleButtonId:
			return m_isReplacePanelVisible ? L"\uE70D" : L"\uE76C";
		case kFindPanelFindNextButtonId:
			return L"\uE74B";
		case kFindPanelFindPrevButtonId:
			return L"\uE74A";
		case kFindPanelOptionsButtonId:
			return L"\uE9E9";
		case kFindPanelCloseButtonId:
			return L"\uE711";
		default:
			return std::wstring{};
		}
	}

	void DrawFindPanelBackground(HDC hdc) const
	{
		if (!m_isFindPanelVisible || ::IsRectEmpty(&m_findPanelRect))
		{
			return;
		}

		const int panelWidth = m_findPanelRect.right - m_findPanelRect.left;
		const int panelHeight = m_findPanelRect.bottom - m_findPanelRect.top;
		if (panelWidth <= 0 || panelHeight <= 0)
		{
			return;
		}

		const int dpiX = static_cast<int>(GetWindowDpiValue(m_hWnd));
		RECT surface{ 0, 0, panelWidth, panelHeight };
		::SetDCBrushColor(hdc, m_findPanelBackgroundColor);
		::FillRect(hdc, &surface, static_cast<HBRUSH>(::GetStockObject(DC_BRUSH)));
		surface.top = surface.bottom - 1;
		::SetDCBrushColor(hdc, m_topBarDividerColor);
		::FillRect(hdc, &surface, static_cast<HBRUSH>(::GetStockObject(DC_BRUSH)));

		const HWND focus = ::GetFocus();
		const auto drawInputFrame = [&](const RECT& frame, HWND input)
		{
			DialogStyle::DrawField(hdc, frame, m_findPanelInputBackgroundColor, m_findPanelInputBorderColor,
				m_findPanelAccentColor, m_findPanelBackgroundColor, focus == input, dpiX);
		};

		drawInputFrame(m_findPanelFindEditFrameRect, m_hFindPanelFindEdit);
		if (m_isReplacePanelVisible)
		{
			drawInputFrame(m_findPanelReplaceEditFrameRect, m_hFindPanelReplaceEdit);
		}
	}

	void DrawFindPanelOptionsPopupBackground(HWND hWndPopup, HDC hdc) const
	{
		if (hWndPopup == nullptr || hdc == nullptr)
		{
			return;
		}

		RECT rcClient{};
		::GetClientRect(hWndPopup, &rcClient);
		if (::IsRectEmpty(&rcClient))
		{
			return;
		}

		const int dpi = static_cast<int>(GetWindowDpiValue(hWndPopup));
		DialogStyle::RoundBox(hdc, rcClient, m_findPanelPopupBackgroundColor, m_findPanelPopupBorderColor,
			1, MulDiv(12, dpi, 96), m_findPanelBackgroundColor);
	}

	bool DrawFindPanelButton(const DRAWITEMSTRUCT* pDrawItem) const
	{
		if (!pDrawItem || !pDrawItem->hDC || pDrawItem->CtlType != ODT_BUTTON || !IsFindPanelButtonControlId(pDrawItem->CtlID))
		{
			return false;
		}

		const int dpiX = static_cast<int>(GetWindowDpiValue(m_hWnd));
		const bool isDisabled = (pDrawItem->itemState & ODS_DISABLED) != 0;
		const bool isPressed = !isDisabled && (pDrawItem->itemState & ODS_SELECTED);
		const bool isHot = !isDisabled && pDrawItem->hwndItem == m_hHotFindPanelButton;
		const bool focused = !isDisabled && m_findKeyboardFocus && ::GetFocus() == pDrawItem->hwndItem;
		const bool isPopupOptionButton = IsFindPanelPopupOptionButtonControlId(pDrawItem->CtlID);
		const bool isIconButton = !isPopupOptionButton && pDrawItem->CtlID != kFindPanelReplaceButtonId &&
			pDrawItem->CtlID != kFindPanelReplaceAllButtonId;
		const bool expanded = pDrawItem->CtlID == kFindPanelOptionsButtonId && m_isFindPanelOptionsPopupVisible;

		const RECT rcTarget = pDrawItem->rcItem;
		const int targetWidth = rcTarget.right - rcTarget.left;
		const int targetHeight = rcTarget.bottom - rcTarget.top;
		HDC hdc = pDrawItem->hDC;
		HDC hdcBuffer = nullptr;
		HBITMAP hBufferBitmap = nullptr;
		HGDIOBJ hOldBufferBitmap = nullptr;
		RECT rc{ rcTarget };

		if (targetWidth > 0 && targetHeight > 0)
		{
			hdcBuffer = ::CreateCompatibleDC(hdc);
			if (hdcBuffer != nullptr)
			{
				hBufferBitmap = ::CreateCompatibleBitmap(hdc, targetWidth, targetHeight);
				if (hBufferBitmap != nullptr)
				{
					hOldBufferBitmap = ::SelectObject(hdcBuffer, hBufferBitmap);
					rc = RECT{ 0, 0, targetWidth, targetHeight };
					hdc = hdcBuffer;
				}
				else
				{
					::DeleteDC(hdcBuffer);
					hdcBuffer = nullptr;
				}
			}
		}

		const auto finishBufferedPaint = [&]() -> bool
		{
			if (hdcBuffer != nullptr)
			{
				::BitBlt(
					pDrawItem->hDC,
					rcTarget.left,
					rcTarget.top,
					targetWidth,
					targetHeight,
					hdcBuffer,
					0,
					0,
					SRCCOPY);
				if (hOldBufferBitmap != nullptr)
				{
					::SelectObject(hdcBuffer, hOldBufferBitmap);
				}
				if (hBufferBitmap != nullptr)
				{
					::DeleteObject(hBufferBitmap);
				}
				::DeleteDC(hdcBuffer);
			}
			return true;
		};

		if (isPopupOptionButton)
		{
			HBRUSH hBaseBrush = ::CreateSolidBrush(m_findPanelPopupBackgroundColor);
			if (hBaseBrush != nullptr)
			{
				::FillRect(hdc, &rc, hBaseBrush);
				::DeleteObject(hBaseBrush);
			}

			if (isPressed || isHot || focused)
			{
				const auto fill = isPressed ? m_findPanelButtonPressedColor :
					isHot ? m_findPanelPopupHoverColor : m_findPanelPopupBackgroundColor;
				RECT highlight = rc;
				::InflateRect(&highlight, -1, 0);
				DialogStyle::RoundBox(hdc, highlight, fill, focused ? m_findPanelAccentColor : fill,
					focused ? MulDiv(2, dpiX, 96) : 0, MulDiv(10, dpiX, 96), m_findPanelPopupBackgroundColor);
			}

			wchar_t caption[128]{};
			::GetWindowTextW(pDrawItem->hwndItem, caption, static_cast<int>(std::size(caption)));
			const HFONT textFont = (m_fontFindPanelText.m_hFont != nullptr)
				? static_cast<HFONT>(m_fontFindPanelText)
				: GetUiFontHandle();
			const HFONT iconFont = (m_fontFindPanelIcons.m_hFont != nullptr)
				? static_cast<HFONT>(m_fontFindPanelIcons)
				: GetToolbarIconFontHandle();
			HFONT hOldTextFont = nullptr;
			if (textFont != nullptr)
			{
				hOldTextFont = reinterpret_cast<HFONT>(::SelectObject(hdc, textFont));
			}
			::SetBkMode(hdc, TRANSPARENT);
			::SetTextColor(hdc, isDisabled ? DialogStyle::BlendColors(m_findPanelButtonTextColor, m_findPanelPopupBackgroundColor, 96) : m_findPanelButtonTextColor);

			RECT rcText = rc;
			const int checkAreaWidth = MulDiv(32, dpiX, 96);
			rcText.left += checkAreaWidth;
			rcText.right -= MulDiv(10, dpiX, 96);
			::DrawTextW(hdc, caption, -1, &rcText, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX | DT_END_ELLIPSIS);

			if (IsFindPanelPopupOptionChecked(pDrawItem->CtlID))
			{
				RECT rcCheck = rc;
				rcCheck.left += MulDiv(8, dpiX, 96);
				rcCheck.right = rcCheck.left + MulDiv(18, dpiX, 96);
				if (iconFont != nullptr)
				{
					::SelectObject(hdc, iconFont);
				}
				::DrawTextW(hdc, L"\uE73E", 1, &rcCheck, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
			}

			if (hOldTextFont != nullptr)
			{
				::SelectObject(hdc, hOldTextFont);
			}
			return finishBufferedPaint();
		}

		// Native selection supplies press feedback for both mouse and Space.
		// A mouse-up immediately returns to hover without a second timer.
		const auto surface = isIconButton ? m_findPanelBackgroundColor : m_findPanelInputBackgroundColor;
		const auto fill = isPressed ? m_findPanelButtonPressedColor :
			isHot || expanded ? m_findPanelButtonHoverColor : surface;
		const auto stroke = focused ? m_findPanelAccentColor :
			isIconButton ? fill : m_findPanelInputBorderColor;
		const auto textColor = isDisabled ? DialogStyle::BlendColors(m_findPanelButtonTextColor, surface, 126) :
			expanded ? m_findPanelAccentColor : m_findPanelButtonTextColor;
		::SetDCBrushColor(hdc, m_findPanelBackgroundColor);
		::FillRect(hdc, &rc, static_cast<HBRUSH>(::GetStockObject(DC_BRUSH)));
		if (!isIconButton || isHot || isPressed || expanded || focused)
			DialogStyle::RoundBox(hdc, rc, fill, stroke, focused ? MulDiv(2, dpiX, 96) :
				isIconButton ? 0 : 1, MulDiv(10, dpiX, 96), m_findPanelBackgroundColor);

		::SetBkMode(hdc, TRANSPARENT);
		wchar_t captionBuffer[128]{};
		std::wstring captionText;
		if (isIconButton)
		{
			captionText = GetFindPanelIconGlyph(pDrawItem->CtlID);
		}
		else
		{
			::GetWindowTextW(pDrawItem->hwndItem, captionBuffer, static_cast<int>(std::size(captionBuffer)));
			captionText = captionBuffer;
		}
		const HFONT drawFont = isIconButton
			? ((m_fontFindPanelIcons.m_hFont != nullptr) ? static_cast<HFONT>(m_fontFindPanelIcons) : GetToolbarIconFontHandle())
			: ((m_fontFindPanelText.m_hFont != nullptr) ? static_cast<HFONT>(m_fontFindPanelText) : GetUiFontHandle());
		HFONT hOldFont = nullptr;
		if (drawFont != nullptr)
		{
			hOldFont = reinterpret_cast<HFONT>(::SelectObject(hdc, drawFont));
		}
		::SetTextColor(hdc, textColor);
		RECT rcText = rc;
		if (!isIconButton)
		{
			rcText.left += 8;
			rcText.right -= 8;
		}
		::DrawTextW(hdc, captionText.c_str(), -1, &rcText, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
		if (hOldFont != nullptr)
		{
			::SelectObject(hdc, hOldFont);
		}

		return finishBufferedPaint();
	}

	int HitTestTopMenuButton(const POINT ptClient) const
	{
		for (size_t i = 0; i < m_topMenuButtonRects.size(); ++i)
		{
			if (::PtInRect(&m_topMenuButtonRects[i], ptClient))
			{
				return static_cast<int>(i);
			}
		}
		return -1;
	}

	void OpenTopMenuPopupByPosition(const int menuPos, const RECT& anchorRect, const int pressedButtonIndex)
	{
		const HMENU hMenu = GetMainMenuHandle();
		if (hMenu == nullptr || menuPos < 0)
		{
			return;
		}

		HMENU hSubMenu = ::GetSubMenu(hMenu, menuPos);
		if (hSubMenu == nullptr)
		{
			return;
		}

		POINT popupOrigin{
			anchorRect.left,
			anchorRect.bottom
		};
		::ClientToScreen(m_hWnd, &popupOrigin);

		m_topMenuPressedIndex = pressedButtonIndex;
		m_topMenuHoveredIndex = pressedButtonIndex;
		InvalidateTopBar();
		::RedrawWindow(m_hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE);

		const UINT commandId = ::TrackPopupMenuEx(
			hSubMenu,
			TPM_LEFTALIGN | TPM_TOPALIGN | TPM_LEFTBUTTON | TPM_RETURNCMD | TPM_NOANIMATION,
			popupOrigin.x,
			popupOrigin.y,
			m_hWnd,
			nullptr);

		m_topMenuPressedIndex = -1;
		m_topMenuHoveredIndex = -1;
		InvalidateTopBar();

		if (commandId != 0)
		{
			::PostMessageW(m_hWnd, WM_COMMAND, MAKEWPARAM(commandId, 0), 0);
		}
	}

	void OpenOverflowTopMenuPopup(const int buttonIndex)
	{
		if (buttonIndex < 0 || buttonIndex >= static_cast<int>(m_topMenuButtonRects.size()))
		{
			return;
		}
		if (m_topMenuOverflowPopupPositions.empty() || m_topMenuOverflowCaptions.empty())
		{
			return;
		}

		CMenu overflowMenu;
		if (!overflowMenu.CreatePopupMenu())
		{
			return;
		}

		for (size_t i = 0; i < m_topMenuOverflowPopupPositions.size() && i < m_topMenuOverflowCaptions.size(); ++i)
		{
			const UINT commandId = kTopMenuOverflowCommandBase + static_cast<UINT>(i);
			::AppendMenuW(overflowMenu, MF_STRING, commandId, m_topMenuOverflowCaptions[i].c_str());
		}

		const RECT anchorRect = m_topMenuButtonRects[static_cast<size_t>(buttonIndex)];
		POINT popupOrigin{
			anchorRect.left,
			anchorRect.bottom
		};
		::ClientToScreen(m_hWnd, &popupOrigin);

		m_topMenuPressedIndex = buttonIndex;
		m_topMenuHoveredIndex = buttonIndex;
		InvalidateTopBar();
		::RedrawWindow(m_hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE);

		const UINT selectedId = ::TrackPopupMenuEx(
			overflowMenu,
			TPM_LEFTALIGN | TPM_TOPALIGN | TPM_LEFTBUTTON | TPM_RETURNCMD | TPM_NOANIMATION,
			popupOrigin.x,
			popupOrigin.y,
			m_hWnd,
			nullptr);

		m_topMenuPressedIndex = -1;
		m_topMenuHoveredIndex = -1;
		InvalidateTopBar();

		int selectedMenuPos = -1;
		if (selectedId >= kTopMenuOverflowCommandBase)
		{
			const size_t selectedIndex = static_cast<size_t>(selectedId - kTopMenuOverflowCommandBase);
			if (selectedIndex < m_topMenuOverflowPopupPositions.size())
			{
				selectedMenuPos = m_topMenuOverflowPopupPositions[selectedIndex];
			}
		}
		if (selectedMenuPos >= 0)
		{
			OpenTopMenuPopupByPosition(selectedMenuPos, anchorRect, buttonIndex);
			return;
		}
	}

	void OpenTopMenuAtIndex(const int buttonIndex)
	{
		if (buttonIndex < 0 || buttonIndex >= static_cast<int>(m_topMenuPopupPositions.size()) || buttonIndex >= static_cast<int>(m_topMenuButtonRects.size()))
		{
			return;
		}

		const int menuPos = m_topMenuPopupPositions[buttonIndex];
		if (menuPos == kTopMenuOverflowMarker)
		{
			OpenOverflowTopMenuPopup(buttonIndex);
			return;
		}

		OpenTopMenuPopupByPosition(menuPos, m_topMenuButtonRects[static_cast<size_t>(buttonIndex)], buttonIndex);
	}

	static std::wstring CleanCommandCaption(std::wstring text)
	{
		text.erase(std::remove(text.begin(), text.end(), L'&'), text.end());
		const size_t tabPos = text.find(L'\t');
		if (tabPos != std::wstring::npos)
		{
			text.resize(tabPos);
		}
		const size_t newlinePos = text.rfind(L'\n');
		if (newlinePos != std::wstring::npos && newlinePos + 1 < text.size())
		{
			text = text.substr(newlinePos + 1);
		}
		return text;
	}

	std::wstring FindMenuCaptionByCommand(HMENU hMenu, const UINT commandId) const
	{
		if (hMenu == nullptr)
		{
			return std::wstring{};
		}
		const int itemCount = ::GetMenuItemCount(hMenu);
		for (int pos = 0; pos < itemCount; ++pos)
		{
			MENUITEMINFOW info{};
			info.cbSize = sizeof(info);
			info.fMask = MIIM_ID | MIIM_STRING | MIIM_SUBMENU | MIIM_FTYPE;
			std::array<wchar_t, 256> caption{};
			info.dwTypeData = caption.data();
			info.cch = static_cast<UINT>(caption.size());
			if (!::GetMenuItemInfoW(hMenu, static_cast<UINT>(pos), TRUE, &info))
			{
				continue;
			}
			if (!(info.fType & MFT_SEPARATOR) && info.wID == commandId)
			{
				return CleanCommandCaption(caption.data());
			}
			std::wstring child = FindMenuCaptionByCommand(info.hSubMenu, commandId);
			if (!child.empty())
			{
				return child;
			}
		}
		return std::wstring{};
	}

	std::wstring GetCommandCaption(const UINT commandId, const UINT fallbackStringId, const wchar_t* fallbackText) const
	{
		std::wstring caption = FindMenuCaptionByCommand(GetMainMenuHandle(), commandId);
		if (!caption.empty())
		{
			return caption;
		}
		if (fallbackStringId != 0)
		{
			caption = CleanCommandCaption(WSTR(fallbackStringId));
			if (!caption.empty())
			{
				return caption;
			}
		}
		return fallbackText != nullptr ? std::wstring(fallbackText) : std::wstring{};
	}

	std::vector<CommandPaletteItem> BuildCommandPaletteItems() const
	{
		const std::wstring filePrefix = CleanCommandCaption(WSTR(IDS_MENU_FILE)) + L": ";
		const std::wstring editPrefix = CleanCommandCaption(WSTR(IDS_MENU_EDIT)) + L": ";
		const std::wstring viewPrefix = CleanCommandCaption(WSTR(IDS_MENU_VIEW)) + L": ";
		const std::wstring themePrefix = GetThemeMenuCaption() + L": ";
		const std::wstring encryptionPrefix = GetEncryptionMenuCaption() + L": ";
		std::vector<CommandPaletteItem> items{

			{ ID_FILE_OPEN, filePrefix + GetCommandCaption(ID_FILE_OPEN, IDS_OPEN_DOCUMENT, L"Open"), L"open ln2 ctrl+o" },
			{ ID_FILE_SAVE, filePrefix + GetCommandCaption(ID_FILE_SAVE, IDS_SAVE_DOCUMENT, L"Save"), L"save ctrl+s" },
			{ ID_FILE_SAVE_AS, filePrefix + GetCommandCaption(ID_FILE_SAVE_AS, IDS_MENUITEM_SAVEAS, L"Save a Copy"), L"save as copy ctrl+shift+s" },
			{ ID_EDIT_FIND, editPrefix + GetCommandCaption(ID_EDIT_FIND, IDS_MENUITEM_FIND, L"Find"), L"find search ctrl+f" },
			{ ID_EDIT_FINDNEXT, editPrefix + GetCommandCaption(ID_EDIT_FINDNEXT, IDS_MENUITEM_FINDNEXT, L"Find Next"), L"find next f3" },
			{ ID_EDIT_FINDPREVIOUS, editPrefix + GetCommandCaption(ID_EDIT_FINDPREVIOUS, IDS_MENUITEM_FINDPREVIOUS, L"Find Previous"), L"find previous shift+f3" },
			{ ID_EDIT_REPLACE_PANEL, editPrefix + GetCommandCaption(ID_EDIT_REPLACE_PANEL, IDS_MENUITEM_REPLACE_PANEL, L"Replace"), L"replace ctrl+h" },
			{ ID_EDIT_SELECT_ALL, editPrefix + GetCommandCaption(ID_EDIT_SELECT_ALL, IDS_MENUITEM_SELECT_ALL, L"Select All"), L"select all ctrl+a" },
			{ ID_ENCRYPTION_SCRYPT, encryptionPrefix + GetEncryptionModernCaption(), L"encryption scrypt modern" },
			{ ID_ENCRYPTION_PBKDF2, encryptionPrefix + GetEncryptionCompatibilityCaption(), L"encryption pbkdf2 compatibility" },
			{ ID_THEME_SYSTEM, themePrefix + GetThemeSystemCaption(), L"theme system" },
			{ ID_THEME_LIGHT, themePrefix + GetThemeLightCaption(), L"theme light" },
			{ ID_THEME_DARK, themePrefix + GetThemeDarkCaption(), L"theme dark" },
			{ ID_NOTE_GOTO, editPrefix + WSTR(IDS_NOTE_GOTO), L"go to line ctrl+g" },
			{ ID_NOTE_DATE, editPrefix + WSTR(IDS_NOTE_DATE), L"time date f5" },
			{ ID_NOTE_WRAP, viewPrefix + WSTR(IDS_NOTE_WRAP), L"word wrap" },
			{ ID_NOTE_SETTINGS, viewPrefix + WSTR(IDS_NOTE_SETTINGS), L"settings Ctrl+," },
			{ ID_MD_BAR, viewPrefix + WSTR(IDS_SETTINGS_TOOLBAR), L"formatting toolbar" },
			{ ID_NOTE_ZOOM_IN, viewPrefix + WSTR(IDS_NOTE_ZOOM_IN), L"zoom in ctrl++" },
			{ ID_NOTE_ZOOM_OUT, viewPrefix + WSTR(IDS_NOTE_ZOOM_OUT), L"zoom out ctrl+-" },
			{ ID_NOTE_ZOOM_RESET, viewPrefix + WSTR(IDS_NOTE_ZOOM_RESET), L"zoom reset ctrl+0" },
			{ ID_APP_ABOUT, CleanCommandCaption(WSTR(ID_APP_ABOUT)), L"about help" }
		};
		if (CanUndoNote()) items.push_back({ ID_EDIT_UNDO, editPrefix + CleanCommandCaption(WSTR(IDS_MENUITEM_UNDO)), L"undo ctrl+z" });
		if (CanRedoNote()) items.push_back({ ID_NOTE_REDO, editPrefix + WSTR(IDS_NOTE_REDO), L"redo ctrl+y" });
		if (CanUpgradeNote())
			items.push_back({ ID_FILE_UPGRADE, filePrefix + WSTR(IDS_UPGRADE_MENU), L"upgrade update exe" });
		if (CanFormatMarkdown())
		{
			items.push_back({ ID_MD_HEADINGS, editPrefix + WSTR(IDS_MD_HEADING), L"markdown heading" });
			items.push_back({ ID_MD_LISTS, editPrefix + WSTR(IDS_MD_LISTS), L"markdown lists" });
			items.push_back({ ID_MD_TABLE, editPrefix + WSTR(IDS_MD_TABLE), L"markdown table" });
			items.push_back({ ID_MARKDOWN_BOLD, editPrefix + L"**Aa**    Ctrl+B", L"markdown bold strong полужирный жирный" });
			items.push_back({ ID_MARKDOWN_ITALIC, editPrefix + L"*Aa*    Ctrl+I", L"markdown italic emphasis курсив" });
			items.push_back({ ID_MARKDOWN_STRIKE, editPrefix + L"~~Aa~~    Ctrl+Shift+X", L"markdown strikethrough зачеркнуть зачёркнутый" });
		}
		return items;
	}

	void ShowCommandPalette()
	{
		if (!m_hWnd)
		{
			return;
		}

		CCommandPaletteDlg dlg;
		dlg.m_dark = m_isDarkThemeApplied;
		dlg.m_items = BuildCommandPaletteItems();
		if (dlg.DoModal(m_hWnd) == IDOK && dlg.m_selectedCommandId != 0)
		{
			::PostMessageW(m_hWnd, WM_COMMAND, MAKEWPARAM(dlg.m_selectedCommandId, 0), 0);
		}
	}

	bool HandleTopBarRightClick(const POINT& ptClient)
	{
		if (!UseCustomTitleBar())
		{
			return false;
		}
		if (ptClient.y < 0 || ptClient.y >= m_nTopBarHeight)
		{
			return false;
		}

		const int menuIndex = HitTestTopMenuButton(ptClient);
		if (menuIndex >= 0)
		{
			OpenTopMenuAtIndex(menuIndex);
			return true;
		}

		if (!IsPointInTitleBar(ptClient) && !IsPointInMenuBar(ptClient))
		{
			return false;
		}

		POINT ptScreen = ptClient;
		::ClientToScreen(m_hWnd, &ptScreen);
		HMENU hSystemMenu = ::GetSystemMenu(m_hWnd, FALSE);
		if (hSystemMenu == nullptr)
		{
			return true;
		}

		const UINT command = static_cast<UINT>(::TrackPopupMenu(
			hSystemMenu,
			TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_TOPALIGN,
			ptScreen.x,
			ptScreen.y,
			0,
			m_hWnd,
			nullptr));
		if (command != 0U)
		{
			::PostMessageW(m_hWnd, WM_SYSCOMMAND, command, 0);
		}
		return true;
	}

	void ExecuteTitleBarButtonCommand(const int buttonIndex)
	{
		UINT systemCommand = 0;
		switch (buttonIndex)
		{
		case kTitleBarButtonMinimize:
			systemCommand = SC_MINIMIZE;
			break;
		case kTitleBarButtonMaximize:
			systemCommand = ::IsZoomed(m_hWnd) ? SC_RESTORE : SC_MAXIMIZE;
			break;
		case kTitleBarButtonClose:
			systemCommand = SC_CLOSE;
			break;
		default:
			return;
		}

		::PostMessageW(m_hWnd, WM_SYSCOMMAND, systemCommand, 0);
	}

	bool IsCaptionButtonHot(int button) const
	{
		return button == m_titleBarHoveredButtonIndex &&
			(m_titleBarPressedButtonIndex < 0 || m_titleBarPressedButtonIndex == button);
	}

	COLORREF GetTitleBarButtonFillColor(int button) const
	{
		if (!IsCaptionButtonHot(button)) return m_titleBarBackgroundColor;
		const bool down = m_titleBarPressedButtonIndex == button;
		if (button == kTitleBarButtonClose)
			return down ? RGB(166, 35, 25) : RGB(196, 43, 28);
		return down ? m_topBarPressedColor : m_topBarHoverColor;
	}

	COLORREF GetTitleBarButtonGlyphColor(int button) const
	{
		return button == kTitleBarButtonClose && IsCaptionButtonHot(button) ? RGB(255, 255, 255) : m_topBarTextColor;
	}

	void DrawTitleBarButtonGlyph(HDC hdc, const int buttonIndex, const RECT& rcButton) const
	{
		if (::IsRectEmpty(&rcButton))
		{
			return;
		}

		const wchar_t* glyph = L"";
		switch (buttonIndex)
		{
		case kTitleBarButtonMinimize:
			glyph = L"\xE921";
			break;
		case kTitleBarButtonMaximize:
			glyph = (::IsZoomed(m_hWnd) != FALSE) ? L"\xE923" : L"\xE922";
			break;
		case kTitleBarButtonClose:
			glyph = L"\xE8BB";
			break;
		default:
			return;
		}

		const HGDIOBJ oldFont = ::SelectObject(hdc, GetTitleBarIconFontHandle());
		::SetBkMode(hdc, TRANSPARENT);
		::SetTextColor(hdc, GetTitleBarButtonGlyphColor(buttonIndex));
		RECT rcGlyph = rcButton;
		::DrawTextW(hdc, glyph, 1, &rcGlyph, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
		::SelectObject(hdc, oldFont);
	}

	void DrawTopBar(HDC hdc)
	{
		RECT rcClient{};
		::GetClientRect(m_hWnd, &rcClient);

		if (UseCustomTitleBar())
		{
			RECT rcTitleBar{ 0, 0, rcClient.right, m_nTopBarHeight };
			CBrush titleBarBrush;
			titleBarBrush.CreateSolidBrush(m_titleBarBackgroundColor);
			::FillRect(hdc, &rcTitleBar, titleBarBrush);
		}
		else
		{
			RECT rcMenuBar{ 0, 0, rcClient.right, m_nTopMenuHeight };
			CBrush menuBarBrush;
			menuBarBrush.CreateSolidBrush(m_topBarBackgroundColor);
			::FillRect(hdc, &rcMenuBar, menuBarBrush);
		}

		HFONT hOldBaseFont = reinterpret_cast<HFONT>(::SelectObject(hdc, GetUiFontHandle()));
		::SetBkMode(hdc, TRANSPARENT);

		const int dpiX = static_cast<int>(GetWindowDpiValue(m_hWnd));
		if (UseCustomTitleBar() && !::IsRectEmpty(&m_topBarIconRect))
		{
			const int gap = MulDiv(8, dpiX, 96);
			const auto oldFont = ::SelectObject(hdc, GetToolbarIconFontHandle());
			::SetTextColor(hdc, m_findPanelAccentColor);
			::DrawTextW(hdc, m_password.empty() || (m_passwordChanged && m_text.empty()) ? L"\uE785" : L"\uE72E",
				1, &m_topBarIconRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
			::SelectObject(hdc, oldFont);
			const int titleEnd = ::IsRectEmpty(&m_topBarTitleRect) ? m_topBarIconRect.right : m_topBarTitleRect.right;
			if (m_titleModified)
			{
				const int radius = MulDiv(3, dpiX, 96);
				const int x = titleEnd + gap;
				const int y = m_topBarIconRect.bottom / 2;
				const RECT dot{ x - radius, y - radius, x + radius, y + radius };
				DialogStyle::RoundBox(hdc, dot, m_findPanelAccentColor, m_findPanelAccentColor, 0,
					2 * radius, m_titleBarBackgroundColor);
			}
			const int divider = titleEnd + 3 * gap;
			RECT separator{ divider, m_nTopBarHeight / 3, divider + 1, m_nTopBarHeight * 2 / 3 };
			::SetDCBrushColor(hdc, m_topBarDividerColor);
			::FillRect(hdc, &separator, static_cast<HBRUSH>(::GetStockObject(DC_BRUSH)));
			if (!::IsRectEmpty(&m_topBarTitleRect))
			{
				::SetTextColor(hdc, m_statusBarTextColor);
				::DrawTextW(hdc, m_displayTitle.c_str(), -1, &m_topBarTitleRect,
					DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
			}
		}

		if (UseCustomTitleBar())
		{
			for (int buttonIndex = 0; buttonIndex < kTitleBarButtonCount; ++buttonIndex)
			{
				const RECT& rcButton = m_titleBarButtonRects[static_cast<size_t>(buttonIndex)];
				if (::IsRectEmpty(&rcButton))
				{
					continue;
				}

				const COLORREF fillColor = GetTitleBarButtonFillColor(buttonIndex);
				if (fillColor != m_titleBarBackgroundColor)
				{
					CBrush buttonBrush;
					buttonBrush.CreateSolidBrush(fillColor);
					::FillRect(hdc, &rcButton, buttonBrush);
				}

				DrawTitleBarButtonGlyph(hdc, buttonIndex, rcButton);
			}
		}

		for (size_t i = 0; i < m_topMenuButtonRects.size(); ++i)
		{
			RECT rcButton = m_topMenuButtonRects[i];
			const auto& caption = m_topMenuCaptions[i];
			const bool pressed = static_cast<int>(i) == m_topMenuPressedIndex;
			if (pressed || static_cast<int>(i) == m_topMenuHoveredIndex)
			{
				RECT highlight = rcButton;
				::InflateRect(&highlight, 0, -MulDiv(8, dpiX, 96));
				const COLORREF fill = pressed ? m_topBarPressedColor : m_topBarHoverColor;
				DialogStyle::RoundBox(hdc, highlight, fill, fill, 0, MulDiv(10, dpiX, 96), m_topBarBackgroundColor);
			}

			::SetTextColor(hdc, m_topBarTextColor);
			::DrawTextW(
				hdc,
				caption.c_str(),
				static_cast<int>(caption.size()),
				&rcButton,
				DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_HIDEPREFIX | DT_END_ELLIPSIS);
		}

		// Visual separator under menu/top bar.
		if (m_nTopBarHeight > 0 && !m_isFindPanelVisible)
		{
			RECT rcHardDivider{
				0,
				m_nTopBarHeight - 1,
				rcClient.right,
				m_nTopBarHeight
			};
			CBrush hardDividerBrush;
			hardDividerBrush.CreateSolidBrush(m_topBarDividerColor);
			::FillRect(hdc, &rcHardDivider, hardDividerBrush);
		}

		::SelectObject(hdc, hOldBaseFont);
	}

	LRESULT OnPaint(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled)
	{
		PAINTSTRUCT ps{};
		HDC hdc = ::BeginPaint(m_hWnd, &ps);
		RECT rcClient{};
		::GetClientRect(m_hWnd, &rcClient);
		RECT rcTopBar{ 0, 0, rcClient.right, m_nTopBarHeight };
		RECT rcPaintTop{};
		if (::IntersectRect(&rcPaintTop, &rcTopBar, &ps.rcPaint))
		{
			HDC hdcMem = ::CreateCompatibleDC(hdc);
			if (hdcMem != nullptr)
			{
				HBITMAP hbmMem = ::CreateCompatibleBitmap(hdc, rcTopBar.right, rcTopBar.bottom);
				if (hbmMem != nullptr)
				{
					HGDIOBJ hOldBitmap = ::SelectObject(hdcMem, hbmMem);
					DrawTopBar(hdcMem);
					::BitBlt(
						hdc,
						rcPaintTop.left,
						rcPaintTop.top,
						rcPaintTop.right - rcPaintTop.left,
						rcPaintTop.bottom - rcPaintTop.top,
						hdcMem,
						rcPaintTop.left,
						rcPaintTop.top,
						SRCCOPY);
					::SelectObject(hdcMem, hOldBitmap);
					::DeleteObject(hbmMem);
				}
				else
				{
					DrawTopBar(hdc);
				}
				::DeleteDC(hdcMem);
			}
			else
			{
				DrawTopBar(hdc);
			}
		}
		const RECT editorBackground{ 0, m_nTopBarHeight, rcClient.right, rcClient.bottom };
		RECT paintInset{};
		if (m_viewBackgroundBrush.m_hBrush && ::IntersectRect(&paintInset, &editorBackground, &ps.rcPaint))
		{
			::FillRect(hdc, &paintInset, m_viewBackgroundBrush.m_hBrush);
		}
		::EndPaint(m_hWnd, &ps);
		bHandled = TRUE;
		return 0;
	}

	LRESULT OnMouseMove(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled)
	{
		if (m_isMenuPopupTracking)
		{
			bHandled = FALSE;
			return 0;
		}

		const POINT pt{
			GET_X_LPARAM(lParam),
			GET_Y_LPARAM(lParam)
		};
		const int hoveredTitleButtonIndex = HitTestTitleBarButton(pt);
		const int hoveredMenuIndex = m_titleBarPressedButtonIndex < 0 ? HitTestTopMenuButton(pt) : -1;
		if (hoveredTitleButtonIndex != m_titleBarHoveredButtonIndex ||
			hoveredMenuIndex != m_topMenuHoveredIndex)
		{
			m_titleBarHoveredButtonIndex = hoveredTitleButtonIndex;
			m_topMenuHoveredIndex = hoveredMenuIndex;
			InvalidateTopBar();
		}

		TRACKMOUSEEVENT tme{ sizeof(tme) };
		tme.dwFlags = TME_LEAVE;
		tme.hwndTrack = m_hWnd;
		::TrackMouseEvent(&tme);

		bHandled = FALSE;
		return 0;
	}

	LRESULT OnMouseLeave(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled)
	{
		if (m_isMenuPopupTracking)
		{
			bHandled = FALSE;
			return 0;
		}

		if (m_titleBarHoveredButtonIndex != -1 || m_topMenuHoveredIndex != -1)
		{
			m_titleBarHoveredButtonIndex = -1;
			m_topMenuHoveredIndex = -1;
			InvalidateTopBar();
		}
		bHandled = FALSE;
		return 0;
	}

	LRESULT OnTimer(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& bHandled)
	{
		if (wParam == kDraftTimer)
		{
			Checkpoint();
			return 0;
		}
		if (wParam == kMarkdownTimer)
		{
			RefreshMarkdown(false);
			return 0;
		}
		if (wParam == kUndoTimer)
		{
			if (!m_composing) FinishTyping();
			return 0;
		}
		bHandled = FALSE;
		return 0;
	}

	LRESULT OnLButtonDown(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled)
	{
		if (!UseCustomTitleBar())
		{
			bHandled = FALSE;
			return 0;
		}

		const POINT pt{
			GET_X_LPARAM(lParam),
			GET_Y_LPARAM(lParam)
		};
		const int titleButtonIndex = HitTestTitleBarButton(pt);
		const int topMenuButtonIndex = HitTestTopMenuButton(pt);
		if (titleButtonIndex >= 0)
		{
			m_titleBarPressedButtonIndex = titleButtonIndex;
			m_titleBarHoveredButtonIndex = titleButtonIndex;
			m_topMenuHoveredIndex = -1;
			::SetCapture(m_hWnd);
			InvalidateTopBar();
			return 0;
		}
		if (topMenuButtonIndex >= 0)
		{
			OpenTopMenuAtIndex(topMenuButtonIndex);
			return 0;
		}
		if (IsPointInTitleBar(pt))
		{
			POINT ptScreen = pt;
			::ClientToScreen(m_hWnd, &ptScreen);
			::ReleaseCapture();
			::SendMessageW(m_hWnd, WM_NCLBUTTONDOWN, HTCAPTION, MAKELPARAM(ptScreen.x, ptScreen.y));
			return 0;
		}

		bHandled = FALSE;
		return 0;
	}

	LRESULT OnLButtonDblClk(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled)
	{
		if (!UseCustomTitleBar())
		{
			bHandled = FALSE;
			return 0;
		}

		const POINT pt{
			GET_X_LPARAM(lParam),
			GET_Y_LPARAM(lParam)
		};
		if (HitTestTopMenuButton(pt) < 0 && IsPointInTitleBar(pt) && HitTestTitleBarButton(pt) < 0)
		{
			::PostMessageW(m_hWnd, WM_SYSCOMMAND, ::IsZoomed(m_hWnd) ? SC_RESTORE : SC_MAXIMIZE, 0);
			return 0;
		}

		bHandled = FALSE;
		return 0;
	}

	LRESULT OnLButtonUp(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled)
	{
		const POINT pt{
			GET_X_LPARAM(lParam),
			GET_Y_LPARAM(lParam)
		};
		if (m_titleBarPressedButtonIndex >= 0)
		{
			const int pressedButtonIndex = m_titleBarPressedButtonIndex;
			const int releasedButtonIndex = HitTestTitleBarButton(pt);
			m_titleBarPressedButtonIndex = -1;
			m_titleBarHoveredButtonIndex = releasedButtonIndex;
			if (::GetCapture() == m_hWnd)
			{
				::ReleaseCapture();
			}
			InvalidateTopBar();
			if (releasedButtonIndex == pressedButtonIndex)
			{
				ExecuteTitleBarButtonCommand(releasedButtonIndex);
				return 0;
			}
		}

		bHandled = FALSE;
		return 0;
	}

	LRESULT OnRButtonUp(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled)
	{
		const POINT pt{
			GET_X_LPARAM(lParam),
			GET_Y_LPARAM(lParam)
		};
		if (HandleTopBarRightClick(pt))
		{
			bHandled = TRUE;
			return 0;
		}

		bHandled = FALSE;
		return 0;
	}

	LRESULT OnContextMenu(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
	{
		if (reinterpret_cast<HWND>(wParam) == m_view.m_hWnd)
		{
			EditorContext(lParam);
			return 0;
		}
		if (!UseCustomTitleBar())
		{
			bHandled = FALSE;
			return 0;
		}

		POINT ptScreen{
			GET_X_LPARAM(lParam),
			GET_Y_LPARAM(lParam)
		};
		if (ptScreen.x == -1 && ptScreen.y == -1)
		{
			RECT rcWindow{};
			::GetWindowRect(m_hWnd, &rcWindow);
			ptScreen.x = rcWindow.left + 24;
			ptScreen.y = rcWindow.top + (m_nTopBarHeight / 2);
		}

		POINT ptClient = ptScreen;
		::ScreenToClient(m_hWnd, &ptClient);
		if (HandleTopBarRightClick(ptClient))
		{
			bHandled = TRUE;
			return 0;
		}

		bHandled = FALSE;
		return 0;
	}

	LRESULT OnNcRButtonUp(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled)
	{
		if (!UseCustomTitleBar())
		{
			bHandled = FALSE;
			return 0;
		}

		POINT ptScreen{
			GET_X_LPARAM(lParam),
			GET_Y_LPARAM(lParam)
		};
		POINT ptClient = ptScreen;
		::ScreenToClient(m_hWnd, &ptClient);
		if (HandleTopBarRightClick(ptClient))
		{
			bHandled = TRUE;
			return 0;
		}

		bHandled = FALSE;
		return 0;
	}

	void ResetPointerState()
	{
		m_titleBarPressedButtonIndex = m_titleBarHoveredButtonIndex = -1;
		m_topMenuPressedIndex = m_topMenuHoveredIndex = -1;
		UpdateHotFindPanelButton(nullptr);
		InvalidateTopBar();
	}

	LRESULT OnCaptureChanged(UINT, WPARAM, LPARAM, BOOL& handled)
	{
		if (m_titleBarPressedButtonIndex >= 0) ResetPointerState();
		handled = FALSE;
		return 0;
	}

	LRESULT OnCancelMode(UINT, WPARAM, LPARAM, BOOL& handled)
	{
		ResetPointerState();
		if (::GetCapture() == m_hWnd) ::ReleaseCapture();
		handled = FALSE;
		return 0;
	}

	void EnsureStatusBarVisibleInPartsMode(const bool forceRefresh = false)
	{
		if (m_hWndStatusBar == nullptr || !::IsWindow(m_hWndStatusBar))
		{
			return;
		}

		const BOOL wasSimpleMode = static_cast<BOOL>(::SendMessageW(m_hWndStatusBar, SB_ISSIMPLE, 0, 0));
		if (wasSimpleMode)
		{
			::SendMessageW(m_hWndStatusBar, SB_SIMPLE, FALSE, 0);
		}
		NormalizeStatusBarStyles();
		const BOOL wasVisible = ::IsWindowVisible(m_hWndStatusBar);
		const bool needsRefresh = forceRefresh || wasSimpleMode != FALSE || wasVisible == FALSE;
		if (!needsRefresh)
		{
			return;
		}

		UINT swpFlags = SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE;
		if (!wasVisible)
		{
			swpFlags |= SWP_SHOWWINDOW;
		}
		::SetWindowPos(
			m_hWndStatusBar,
			nullptr,
			0,
			0,
			0,
			0,
			swpFlags);
		::SendMessageW(m_hWndStatusBar, WM_SIZE, 0, 0);
		::InvalidateRect(m_hWndStatusBar, nullptr, FALSE);
	}

	LRESULT OnEnterMenuLoop(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled)
	{
		m_isMenuPopupTracking = true;
		if (const HMENU edit = ::GetSubMenu(GetMainMenuHandle(), 1))
		{
			::EnableMenuItem(edit, ID_EDIT_UNDO, MF_BYCOMMAND | (CanUndoNote() ? MF_ENABLED : MF_GRAYED));
			::EnableMenuItem(edit, ID_NOTE_REDO, MF_BYCOMMAND | (CanRedoNote() ? MF_ENABLED : MF_GRAYED));
		}
		if (const HMENU view = ::GetSubMenu(GetMainMenuHandle(), 2))
		{
			::CheckMenuItem(view, ID_NOTE_WRAP, MF_BYCOMMAND | (IsWordWrapEnabled() ? MF_CHECKED : MF_UNCHECKED));
			::CheckMenuItem(view, ID_MD_BAR, MF_BYCOMMAND | (m_showFormatBar ? MF_CHECKED : MF_UNCHECKED));
		}
		if (const HMENU file = ::GetSubMenu(GetMainMenuHandle(), 0))
			::EnableMenuItem(file, ID_FILE_UPGRADE, MF_BYCOMMAND | (CanUpgradeNote() ? MF_ENABLED : MF_GRAYED));
		bHandled = TRUE;
		return 0;
	}

	LRESULT OnExitMenuLoop(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled)
	{
		m_isMenuPopupTracking = false;
		EnsureStatusBarVisibleInPartsMode();
		UpdateStatusBar();
		bHandled = TRUE;
		return 0;
	}

	LRESULT OnMenuSelect(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled)
	{
		if (!m_isMenuPopupTracking)
		{
			EnsureStatusBarVisibleInPartsMode();
			UpdateStatusBar();
		}
		bHandled = TRUE;
		return 0;
	}

	bool SetViewTextWithoutTracking(const std::string& text, const UndoBuffer* selection = nullptr)
	{
		m_ignoreEditNotifications = true;
		auto source = utf8_to_wstring(text);
		const bool loaded = (text.empty() || !source.empty()) && LockNote::LoadEditorText(m_view, source);
		CryptoPP::SecureWipeBuffer(source.data(), source.size());
		if (loaded && selection) m_view.SetSel(selection->m_nStartChar, selection->m_nEndChar);
		RefreshMarkdown(true);
		m_view.SetModify(FALSE);
		m_ignoreEditNotifications = false;
		return loaded;
	}

// Handler prototypes (uncomment arguments if needed):
//	LRESULT MessageHandler(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/)
//	LRESULT CommandHandler(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
//	LRESULT NotifyHandler(int /*idCtrl*/, LPNMHDR /*pnmh*/, BOOL& /*bHandled*/)

	void UpdateStatusBar()
	{
		m_formatBar.SetHistory(!m_undo.empty(), !m_redo.empty());
		if (!m_view.m_hWnd)
		{
			return;
		}
		const int length = LockNote::EditorLength(m_view);
		UpdateDocumentState(length);
		if (!m_hWndStatusBar || m_statsFormat.empty())
		{
			return;
		}
		DWORD start = 0;
		::SendMessageW(m_hWndClient, EM_GETSEL, reinterpret_cast<WPARAM>(&start), 0);
		LockNote::NotePosition position;
		if (!LockNote::GetNotePosition(m_view, static_cast<long>(start), position))
		{
			position.total = m_view.GetLineCount();
			position.line = m_view.LineFromChar(static_cast<int>(start)) + 1;
			position.column = static_cast<int>(start) - m_view.LineIndex(position.line - 1) + 1;
		}
		wchar_t stats[192]{};
		swprintf_s(stats, m_statsFormat.c_str(), static_cast<int>(position.total), length,
			static_cast<int>(position.line), static_cast<int>(position.column));
		const wchar_t* profile = m_kdfMode == AESLayer::KdfMode::Scrypt
			? L"scrypt    \u00B7    UTF-8" : L"PBKDF2-SHA256    \u00B7    UTF-8";
		wchar_t zoomedProfile[64]{};
		if (m_noteZoom != 100)
		{
			swprintf_s(zoomedProfile, L"%d%%   \u00B7   %s", m_noteZoom, profile);
			profile = zoomedProfile;
		}
		const wchar_t* values[kStatusBarParts]{ stats, profile };
		for (int i = 0; i < kStatusBarParts; ++i)
		{
			if (m_statusBarPartTexts[i] == values[i]) continue;
			// Early theme updates can arrive before SB_SETPARTS creates the right part.
			if (::SendMessageW(m_hWndStatusBar, SB_SETTEXTW, i | SBT_NOBORDERS, reinterpret_cast<LPARAM>(values[i])))
				m_statusBarPartTexts[i] = values[i];
		}
	}

	void CheckFontSize()
	{
		// check the correct menu item
		HMENU hMenu = GetMainMenuHandle();
		CMenuHandle menu(hMenu);
		menu.CheckMenuItem(ID_VIEW_FONTSIZE_9, MF_UNCHECKED);
		menu.CheckMenuItem(ID_VIEW_FONTSIZE_10, MF_UNCHECKED);
		menu.CheckMenuItem(ID_VIEW_FONTSIZE_12, MF_UNCHECKED);
		menu.CheckMenuItem(ID_VIEW_FONTSIZE_14, MF_UNCHECKED);
		switch (m_nFontSize)
		{
		case 9:
			menu.CheckMenuItem(ID_VIEW_FONTSIZE_9, MF_CHECKED);
			break;
		case 12:
			menu.CheckMenuItem(ID_VIEW_FONTSIZE_12, MF_CHECKED);
			break;
		case 14:
			menu.CheckMenuItem(ID_VIEW_FONTSIZE_14, MF_CHECKED);
			break;
		case 10:
			menu.CheckMenuItem(ID_VIEW_FONTSIZE_10, MF_CHECKED);
		};
	}

	LRESULT OnViewFontSize(WORD, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		// get selected font size and check the correct menuitem
		int nOldFontSize = m_nFontSize;

		switch (wID)
		{
		case ID_VIEW_FONTSIZE_9:
			m_nFontSize = 9;
			break;
		case ID_VIEW_FONTSIZE_12:
			m_nFontSize = 12;
			break;
		case ID_VIEW_FONTSIZE_14:
			m_nFontSize = 14;
			break;
		case ID_VIEW_FONTSIZE_10:
		default:
			m_nFontSize = 10;
		}
		CheckFontSize();

		RebuildEditorFont(static_cast<int>(GetWindowDpiValue(m_hWnd)));
		UpdateStatusBar();

		if (m_nFontSize != nOldFontSize)
		{
			m_bTraitsChanged = true;
		}
		return 0;
	}

	void CheckFontTypeFace()
	{
		// check the correct menu item
		HMENU hMenu = GetMainMenuHandle();
		CMenuHandle menu(hMenu);
		menu.CheckMenuItem(ID_FONT_ARIAL, MF_UNCHECKED);
		menu.CheckMenuItem(ID_FONT_COURIER_NEW, MF_UNCHECKED);
		menu.CheckMenuItem(ID_FONT_LUCIDA_CONSOLE, MF_UNCHECKED);
		menu.CheckMenuItem(ID_FONT_TAHOMA, MF_UNCHECKED);
		menu.CheckMenuItem(ID_FONT_VERDANA, MF_UNCHECKED);
		menu.CheckMenuItem(ID_FONT_CONSOLAS, MF_UNCHECKED);
		menu.CheckMenuItem(ID_FONT_CASCADIA_CODE, MF_UNCHECKED);
		if (m_strFontName == "Arial")
		{
			menu.CheckMenuItem(ID_FONT_ARIAL, MF_CHECKED);
		}
		else if (m_strFontName == "Courier New")
		{
			menu.CheckMenuItem(ID_FONT_COURIER_NEW, MF_CHECKED);
		}
		else if (m_strFontName == "Tahoma")
		{
			menu.CheckMenuItem(ID_FONT_TAHOMA, MF_CHECKED);
		}
		else if (m_strFontName == "Verdana")
		{
			menu.CheckMenuItem(ID_FONT_VERDANA, MF_CHECKED);
		}
		else if (m_strFontName == "Lucida Console")
		{
			menu.CheckMenuItem(ID_FONT_LUCIDA_CONSOLE, MF_CHECKED);
		}
		else if (m_strFontName == "Consolas")
		{
			menu.CheckMenuItem(ID_FONT_CONSOLAS, MF_CHECKED);
		}
		else if (m_strFontName == "Cascadia Code")
		{
			menu.CheckMenuItem(ID_FONT_CASCADIA_CODE, MF_CHECKED);
		}
		else
		{
			menu.CheckMenuItem(ID_FONT_LUCIDA_CONSOLE, MF_CHECKED);
		}
	}

	LRESULT OnViewFontTypeFace(WORD, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		// get selected font name and check the correct menu item
		std::string strOldFontName = m_strFontName;
		switch (wID)
		{
		case ID_FONT_ARIAL:
			m_strFontName = NAME_FONT_ARIAL;
			break;
		case ID_FONT_COURIER_NEW:
			m_strFontName = NAME_FONT_COURIER_NEW;
			break;
		case ID_FONT_TAHOMA:
			m_strFontName = NAME_FONT_TAHOMA;
			break;
		case ID_FONT_VERDANA:
			m_strFontName = NAME_FONT_VERDANA;
			break;
		case ID_FONT_LUCIDA_CONSOLE:
			m_strFontName = NAME_FONT_LUCIDA_CONSOLE;
			break;
		case ID_FONT_CASCADIA_CODE:
			m_strFontName = NAME_FONT_CASCADIA_CODE;
			break;
		case ID_FONT_CONSOLAS:
		default:
			wID = ID_FONT_CONSOLAS;
			m_strFontName = NAME_FONT_CONSOLAS;
		}
		CheckFontTypeFace();

		RebuildEditorFont(static_cast<int>(GetWindowDpiValue(m_hWnd)));
		UpdateStatusBar();

		if (strOldFontName != m_strFontName)
		{
			m_bTraitsChanged = true;
		}
		return 0;
	}

	void CheckLanguage(WORD wID)
	{
		// check the correct menu item
		HMENU hMenu = GetMainMenuHandle();
		CMenuHandle menu(hMenu);
		for (const auto& langid : m_languages)
		{
			menu.CheckMenuItem(langid.first, MF_UNCHECKED);
		}
		menu.CheckMenuItem(wID, MF_CHECKED);
	}

	void UpdateThemeMenuChecks()
	{
		HMENU hMenu = GetMainMenuHandle();
		if (hMenu == nullptr)
		{
			return;
		}

		CMenuHandle menu(hMenu);
		const ThemeMode activeMode = ParseThemeMode(m_nThemeMode);
		menu.CheckMenuItem(ID_THEME_SYSTEM, MF_BYCOMMAND | (activeMode == ThemeMode::System ? MF_CHECKED : MF_UNCHECKED));
		menu.CheckMenuItem(ID_THEME_LIGHT, MF_BYCOMMAND | (activeMode == ThemeMode::Light ? MF_CHECKED : MF_UNCHECKED));
		menu.CheckMenuItem(ID_THEME_DARK, MF_BYCOMMAND | (activeMode == ThemeMode::Dark ? MF_CHECKED : MF_UNCHECKED));
	}

	LRESULT OnChangeLanguage(WORD, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		// set UI language
		const auto langIt = m_languages.find(wID);
		if (langIt == m_languages.end())
		{
			return 0;
		}
		m_nLanguage = wID;
		ApplyPreferredUiLanguage(wID);
		// refresh all menu items
		UpdateControlItemTexts();

		// refresh status bar
		UpdateStatusBar();

		// redraw the whole window
		Invalidate(FALSE);
		::RedrawWindow(m_hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE | RDW_ALLCHILDREN);

		// set checkmark to selected language
		CheckLanguage(wID);
		RefreshTopMenuLayout();
		InvalidateTopBar();

		// remember language to save it on exit
		m_bTraitsChanged = true;

		return 0;
	}

	LRESULT OnChangeTheme(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		const ThemeMode oldMode = ParseThemeMode(m_nThemeMode);
		switch (wID)
		{
		case ID_THEME_LIGHT:
			m_nThemeMode = static_cast<int>(ThemeMode::Light);
			break;
		case ID_THEME_DARK:
			m_nThemeMode = static_cast<int>(ThemeMode::Dark);
			break;
		case ID_THEME_SYSTEM:
		default:
			m_nThemeMode = static_cast<int>(ThemeMode::System);
			break;
		}

		if (oldMode != ParseThemeMode(m_nThemeMode))
		{
			m_bTraitsChanged = true;
		}

		UpdateThemeMenuChecks();
		ApplyTheme();
		RefreshTopMenuLayout();
		InvalidateTopBar();
		return 0;
	}

	LRESULT OnSettingChange(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled)
	{
		bHandled = FALSE;
		if (ParseThemeMode(m_nThemeMode) == ThemeMode::System)
		{
			ApplyTheme();
		}
		return 0;
	}

	LRESULT OnGetMinMaxInfo(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled)
	{
		auto* pMinMaxInfo = reinterpret_cast<MINMAXINFO*>(lParam);
		if (pMinMaxInfo != nullptr)
		{
			const UINT dpi = GetWindowDpiValue(m_hWnd);
			const int minTrackWidth = MulDiv(kMinimumWindowTrackWidth, static_cast<int>((std::max)(dpi, 96U)), 96);
			const int minTrackHeight = MulDiv(kMinimumWindowTrackHeight, static_cast<int>((std::max)(dpi, 96U)), 96);
			pMinMaxInfo->ptMinTrackSize.x =
				static_cast<LONG>((std::max)(static_cast<int>(pMinMaxInfo->ptMinTrackSize.x), minTrackWidth));
			pMinMaxInfo->ptMinTrackSize.y =
				static_cast<LONG>((std::max)(static_cast<int>(pMinMaxInfo->ptMinTrackSize.y), minTrackHeight));
		}
		bHandled = FALSE;
		return 0;
	}

	LRESULT OnNcCalcSize(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
	{
		if (!UseCustomTitleBar())
		{
			bHandled = FALSE;
			return 0;
		}

		if (wParam == FALSE || lParam == 0)
		{
			bHandled = TRUE;
			return 0;
		}

		auto* const pNcCalcSize = reinterpret_cast<NCCALCSIZE_PARAMS*>(lParam);
		if (pNcCalcSize != nullptr && ::IsZoomed(m_hWnd))
		{
			const UINT dpi = GetWindowDpiValue(m_hWnd);
			const int resizeBorderX = GetResizeBorderThicknessXForDpi(dpi);
			const int resizeBorderY = GetResizeBorderThicknessYForDpi(dpi);
			pNcCalcSize->rgrc[0].left += resizeBorderX;
			pNcCalcSize->rgrc[0].right -= resizeBorderX;
			pNcCalcSize->rgrc[0].top += resizeBorderY;
			pNcCalcSize->rgrc[0].bottom -= resizeBorderY;
		}

		bHandled = TRUE;
		return 0;
	}

	LRESULT OnNcHitTest(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled)
	{
		if (!UseCustomTitleBar())
		{
			bHandled = FALSE;
			return 0;
		}

		const POINT ptScreen{
			GET_X_LPARAM(lParam),
			GET_Y_LPARAM(lParam)
		};
		POINT ptClient = ptScreen;
		::ScreenToClient(m_hWnd, &ptClient);

		const int resizeHit = HitTestWindowResizeEdges(ptClient, true);
		if (resizeHit != HTCLIENT)
		{
			bHandled = TRUE;
			return resizeHit;
		}

		if (HitTestTitleBarButton(ptClient) >= 0)
		{
			bHandled = TRUE;
			return HTCLIENT;
		}
		if (IsPointInMenuBar(ptClient))
		{
			bHandled = TRUE;
			return HTCLIENT;
		}
		if (IsPointInTitleBar(ptClient))
		{
			bHandled = TRUE;
			return HTCAPTION;
		}

		bHandled = TRUE;
		return HTCLIENT;
	}

	LRESULT OnNcActivate(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& bHandled)
	{
		if (!UseCustomTitleBar())
		{
			InvalidateTopBar();
			bHandled = FALSE;
			return 0;
		}

		bHandled = TRUE;
		InvalidateTopBar();
		return ::DefWindowProcW(m_hWnd, WM_NCACTIVATE, wParam, static_cast<LPARAM>(-1));
	}

	LRESULT OnCtlColorEdit(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
	{
		HDC hdc = reinterpret_cast<HDC>(wParam);
		HWND hwndChild = reinterpret_cast<HWND>(lParam);
		if (hwndChild == m_view.m_hWnd && m_viewBackgroundBrush.m_hBrush)
		{
			::SetTextColor(hdc, m_viewTextColor);
			::SetBkColor(hdc, m_viewBackgroundColor);
			return reinterpret_cast<LRESULT>(m_viewBackgroundBrush.m_hBrush);
		}
		if ((hwndChild == m_hFindPanelFindEdit || hwndChild == m_hFindPanelReplaceEdit) &&
			m_findPanelInputBrush.m_hBrush)
		{
			::SetTextColor(hdc, m_findPanelButtonTextColor);
			::SetBkColor(hdc, m_findPanelInputBackgroundColor);
			return reinterpret_cast<LRESULT>(m_findPanelInputBrush.m_hBrush);
		}
		bHandled = FALSE;
		return 0;
	}

	LRESULT OnCtlColorStatic(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
	{
		HDC hdc = reinterpret_cast<HDC>(wParam);
		HWND hwndChild = reinterpret_cast<HWND>(lParam);
		if (hwndChild == m_hWndStatusBar && m_statusBarBackgroundBrush.m_hBrush)
		{
			::SetTextColor(hdc, m_statusBarTextColor);
			::SetBkColor(hdc, m_statusBarBackgroundColor);
			return reinterpret_cast<LRESULT>(m_statusBarBackgroundBrush.m_hBrush);
		}
		if (hwndChild == m_hFindPanelStatusLabel && m_findPanelInputBrush.m_hBrush)
		{
			const bool isNoMatch = hwndChild == m_hFindPanelStatusLabel && m_findPanelMatchCount == 0 && !m_strSearchString.empty();
			::SetTextColor(hdc, isNoMatch ? (m_isDarkThemeApplied ? RGB(255, 161, 152) : RGB(171, 45, 37)) : m_statusBarTextColor);
			::SetBkMode(hdc, TRANSPARENT);
			::SetBkColor(hdc, m_findPanelInputBackgroundColor);
			return reinterpret_cast<LRESULT>(m_findPanelInputBrush.m_hBrush);
		}
		bHandled = FALSE;
		return 0;
	}

	LRESULT OnDrawItem(UINT, WPARAM, LPARAM lParam, BOOL& handled)
	{
		handled = DrawFindPanelButton(reinterpret_cast<const DRAWITEMSTRUCT*>(lParam));
		return handled;
	}

	// Keep the native status bar and its accessible text. Paint both parts in one
	// pass so the system never draws a light separator between dark sections.
	void PaintStatusBar(HDC target) const
	{
		RECT bar{};
		if (!target || !::GetClientRect(m_hWndStatusBar, &bar) || ::IsRectEmpty(&bar)) return;
		CMemoryDC dc(target, bar);
		dc.FillSolidRect(&bar, m_statusBarBackgroundColor);
		dc.FillSolidRect(0, 0, bar.right, 1, m_statusBarDividerColor);
		dc.SelectFont(GetUiFontHandle());
		dc.SetBkMode(TRANSPARENT);
		dc.SetTextColor(m_statusBarTextColor);
		for (int i = 0; i < kStatusBarParts; ++i)
		{
			RECT bounds{};
			if (!::SendMessageW(m_hWndStatusBar, SB_GETRECT, i, reinterpret_cast<LPARAM>(&bounds))) continue;
			if (i == 0) bounds.left += m_editorBaseMarginPx;
			else bounds.right -= m_editorBaseMarginPx;
			::DrawTextW(dc, m_statusBarPartTexts[i].c_str(), -1, &bounds,
				DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX | (i == 0 ? DT_LEFT : DT_RIGHT));
		}
	}

	LRESULT OnEraseBkgnd(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/)
	{
		UNREFERENCED_PARAMETER(wParam);
		return TRUE;
	}

	const int GetLanguage() const
	{
		return m_nLanguage;
	}

	void SetLanguage(int language)
	{
		const WORD id = language ? static_cast<WORD>(language) : PRIMARYLANGID(::GetUserDefaultUILanguage());
		m_nLanguage = m_languages.contains(id) ? id : LANG_ENGLISH;
		ApplyPreferredUiLanguage(static_cast<WORD>(m_nLanguage));
	}

	LRESULT OnDropFiles(UINT, WPARAM wParam, LPARAM, BOOL&)
	{
		const auto drop = reinterpret_cast<HDROP>(wParam);
		const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
		std::vector<std::wstring> paths;
		for (UINT i = 0; i < count; ++i)
		{
			const UINT length = DragQueryFileW(drop, i, nullptr, 0);
			std::wstring path(length + 1, L'\0');
			path.resize(DragQueryFileW(drop, i, path.data(), length + 1));
			paths.push_back(std::move(path));
		}
		DragFinish(drop);
		if (paths.size() == 1 && LockNote::Core::FileDocumentService::HasModernDocumentExtension(paths.front()))
		{
			if (!OpenDocumentWindow(paths.front()))
				Utils::ShowNoteMessage(*this, WSTR(IDS_OPEN_FAILED), MB_OK | MB_ICONERROR, ShouldUseDarkTheme());
		}
		else
		{
			ImportTextFiles(*this, paths, m_isDarkThemeApplied);
		}
		return 0;
	}

	bool OpenDocumentWindow(const std::wstring& path)
	{
		if (!LockNote::Core::FileDocumentService::HasModernDocumentExtension(path) ||
			path.find(L'"') != std::wstring::npos || !m_moduleVersion ||
			Utils::ReadFileVersion(m_modulePath) != m_moduleVersion)
		{
			return false;
		}
		std::wstring command = L"\"" + m_modulePath + L"\" \"" + path + L"\"";
		STARTUPINFOW startup{};
		startup.cb = sizeof(startup);
		PROCESS_INFORMATION process{};
		if (!::CreateProcessW(m_modulePath.c_str(), command.data(), nullptr, nullptr, FALSE,
			0, nullptr, nullptr, &startup, &process))
		{
			return false;
		}
		::CloseHandle(process.hThread);
		::CloseHandle(process.hProcess);
		return true;
	}

	LRESULT OnFileOpen(WORD, WORD, HWND, BOOL&)
	{
		CFileDialog dlg(TRUE, L"ln2", nullptr, OFN_HIDEREADONLY | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR,
			L"LockNote (*.ln2)\0*.ln2\0", *this);
		if (dlg.DoModal() == IDOK && !OpenDocumentWindow(dlg.m_szFileName))
		{
			Utils::ShowNoteMessage(*this, WSTR(IDS_OPEN_FAILED), MB_OK | MB_ICONERROR, ShouldUseDarkTheme());
		}
		return 0;
	}

	bool CanUpgradeNote() const
	{
		return m_cleanTemplate && m_password.empty() && !m_passwordChanged && m_text.empty() &&
			m_view.m_hWnd && !m_view.GetModify() && LockNote::EditorLength(m_view) == 0;
	}

	void ShowUpgradeResult(const std::wstring& path, LockNote::Upgrade::Result result, bool keepBackup = false)
	{
		using Result = LockNote::Upgrade::Result;
		UINT message = IDS_UPGRADE_FAILED;
		UINT icon = MB_ICONWARNING;
		switch (result)
		{
		case Result::Success:
			message = keepBackup ? IDS_UPGRADE_BACKUP_SAVED : IDS_UPGRADE_SUCCESS;
			icon = MB_ICONINFORMATION;
			break;
		case Result::BackupKept: message = IDS_UPGRADE_BACKUP_SAVED; break;
		case Result::WrongPassword: message = IDS_INVALID_PASSWORD; break;
		case Result::InvalidNote: message = IDS_UPGRADE_INVALID; break;
		case Result::AlreadyCurrent:
			message = IDS_UPGRADE_CURRENT;
			icon = MB_ICONINFORMATION;
			break;
		case Result::Busy: message = IDS_UPGRADE_BUSY; break;
		case Result::RecoveryPending: message = IDS_UPGRADE_RECOVERY; break;
		case Result::BackupExists: message = IDS_UPGRADE_BACKUP_EXISTS; break;
		case Result::Failed: icon = MB_ICONERROR; break;
		case Result::CheckFiles:
			message = IDS_UPGRADE_CHECK_FILES;
			icon = MB_ICONERROR;
			break;
		}
		auto text = WSTR(message);
		if (message == IDS_UPGRADE_BACKUP_SAVED || message == IDS_UPGRADE_BACKUP_EXISTS)
			text += L"\n\n" + path + L".bak";
		else if (message == IDS_UPGRADE_CHECK_FILES)
			text += L"\n\n" + path + L"\n" + path + L".bak";
		Utils::ShowNoteMessage(*this, text, MB_OK | icon, ShouldUseDarkTheme());
	}

	LRESULT OnFileUpgrade(WORD, WORD, HWND, BOOL&)
	{
		using Result = LockNote::Upgrade::Result;
		if (!IsWindowEnabled() || !CanUpgradeNote()) return 0;
		const auto title = WSTR(IDS_UPGRADE_TITLE);
		CFileDialog file(TRUE, L"exe", nullptr, OFN_HIDEREADONLY | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR |
			OFN_DONTADDTORECENT | OFN_NODEREFERENCELINKS, L"LockNote (*.exe)\0*.exe\0", *this);
		file.m_ofn.lpstrTitle = title.c_str();
		if (file.DoModal() != IDOK || !CanUpgradeNote()) return 0;

		// Expand the Windows short name before deriving the draft and backup names.
		std::array<wchar_t, MAX_PATH> expanded{};
		const DWORD length = ::GetLongPathNameW(file.m_szFileName, expanded.data(), MAX_PATH);
		if (!length || length >= expanded.size())
		{
			ShowUpgradeResult(file.m_szFileName, Result::Failed);
			return 0;
		}
		const std::wstring path(expanded.data(), length);
		const auto expected = Utils::ReadFileVersion(path, true);
		if (!expected || expected == m_moduleVersion || !Utils::HasExtension(wstring_to_utf8(path), ".exe"))
		{
			ShowUpgradeResult(path, expected ? Result::InvalidNote : Result::Failed);
			return 0;
		}
		const auto neighbors = LockNote::Upgrade::CheckNeighbors(path);
		if (neighbors != Result::Success)
		{
			ShowUpgradeResult(path, neighbors);
			return 0;
		}
		CPasswordDlg::UpgradeRequest request{ path, expected, m_moduleVersion };
		CPasswordDlg dialog(request, m_isDarkThemeApplied);
		if (dialog.DoModal(m_hWnd) == IDOK)
			ShowUpgradeResult(path, request.result, request.keepBackup);
		m_view.SetFocus();
		return 0;
	}

	void DraftWarning(UINT message)
	{
		if (m_draftWarned) return;
		m_draftWarned = true;
		Utils::ShowNoteMessage(m_hWnd, WSTR(message), MB_OK | MB_ICONWARNING, ShouldUseDarkTheme());
	}

	bool PrepareRecovery(const std::optional<Utils::FileVersion>& version, bool opening = true)
	{
		using State = LockNote::RecoveryDraft::State;
		const auto& path = m_documentPath.empty() ? m_modulePath : m_documentPath;
		std::string restored;
		const auto state = m_draft.open(path, version, m_text, m_password,
			LockNote::Core::ParseKdfModeValue(GetKdfMode()), restored);
		if (state == State::Absent)
		{
			m_draftWarned = false;
			return true;
		}
		if (state == State::Conflict)
		{
			DraftWarning(IDS_DRAFT_CONFLICT);
			return true;
		}
		if (state == State::Restorable)
		{
			if (!opening)
			{
				// A file appeared between commit and rearming. Never take it over.
				CryptoPP::SecureWipeBuffer(restored.data(), restored.size());
				m_draft.disable();
				DraftWarning(IDS_DRAFT_CONFLICT);
				return true;
			}
			const int choice = Utils::ShowNoteMessage(nullptr, WSTR(IDS_RECOVER_DRAFT),
				MB_YESNOCANCEL | MB_ICONQUESTION | MB_DEFBUTTON3, ShouldUseDarkTheme());
			if (choice == IDYES)
			{
				m_restored.emplace(std::move(restored));
				return true;
			}
			CryptoPP::SecureWipeBuffer(restored.data(), restored.size());
			if (choice != IDNO) return false;
		}
		if (!m_draft.discard()) DraftWarning(IDS_DRAFT_CONFLICT);
		return true;
	}

	void ScheduleDraft()
	{
		if (!m_draft.enabled() || m_draftPending) return;
		// Start at the first keystroke. Continuous typing must not starve recovery.
		m_draftPending = ::SetTimer(m_hWnd, kDraftTimer, kDraftDelayMs, nullptr) != 0;
		if (!m_draftPending) DraftWarning(IDS_DRAFT_ERROR);
	}

	void Checkpoint()
	{
		if (m_draft.busy() || m_composing) return;
		::KillTimer(m_hWnd, kDraftTimer);
		if (!m_draft.finish() && !m_draftWarned)
		{
			DraftWarning(IDS_DRAFT_ERROR);
			// A temporary lock may have cleared while the warning was visible.
			// Retry once even if the user stopped typing.
			if (!m_draftPending)
			{
				ScheduleDraft();
				return;
			}
		}
		if (!m_draftPending) return;
		m_draftPending = false;
		auto edit = m_typing ? GetText() : std::string{};
		const auto& text = m_typing ? edit : m_currentBuffer.m_strText;
		const bool changed = text != m_text;
		const bool ok = changed ? m_draft.start(text) : m_draft.discard();
		CryptoPP::SecureWipeBuffer(edit.data(), edit.size());
		if (!ok) DraftWarning(IDS_DRAFT_ERROR);
		else if (changed) ::SetTimer(m_hWnd, kDraftTimer, 250, nullptr);
	}

	void ClearDraft()
	{
		::KillTimer(m_hWnd, kDraftTimer);
		m_draftPending = false;
		if (!m_draft.discard()) DraftWarning(IDS_DRAFT_CONFLICT);
	}

	bool SaveCurrentDocument(const std::string& text)
	{
		if (m_password.empty() && (!text.empty() || !m_documentPath.empty()))
		{
			std::string password = GetNewPasswordDlg(*this, m_isDarkThemeApplied);
			if (password.empty())
			{
				return false;
			}
			m_password = std::move(password);
			m_passwordChanged = true;
		}

		// If both writes fail, retry the checkpoint even without another keystroke.
		if (!m_draft.finish()) ScheduleDraft();
		bool saved = false;
		if (m_documentPath.empty())
		{
			saved = SaveTextToFile(wstring_to_utf8(m_modulePath), text, m_password, &m_moduleVersion);
		}
		else
		{
			auto result = LockNote::Core::FileDocumentService::SaveModernDocument(m_documentPath, text,
				m_password, LockNote::Core::ParseKdfModeValue(GetKdfMode()), m_documentSnapshot);
			if (result.succeeded)
			{
				m_documentSnapshot = std::move(result.documentText);
				saved = true;
			}
			else if (result.errorCode == "document-changed")
			{
				if (text != m_text) ScheduleDraft();
				Utils::ShowNoteMessage(*this, WSTR(IDS_DOCUMENT_CHANGED), MB_OK | MB_ICONWARNING, ShouldUseDarkTheme());
				return false;
			}
		}
		if (!saved)
		{
			if (text != m_text) ScheduleDraft();
			Utils::ShowNoteMessage(*this, WSTR(IDS_SAVE_FAILED), MB_OK | MB_ICONERROR, ShouldUseDarkTheme());
			return false;
		}
		if (text.empty() && m_documentPath.empty())
		{
			CryptoPP::SecureWipeBuffer(m_password.data(), m_password.size());
			m_password.clear();
		}
		ClearDraft();
		m_text = text;
		FinishTyping();
		PrepareRecovery(m_documentPath.empty() ? m_moduleVersion : Utils::ReadFileVersion(m_documentPath), false);
		m_cleanTemplate = false;
		m_passwordChanged = m_kdfChanged = m_bTraitsChanged = false;
		RefreshTopMenuLayout();
		m_view.SetModify(FALSE);
		UpdateStatusBar();
		return true;
	}

	LRESULT OnFileSave(WORD, WORD, HWND, BOOL&)
	{
		FinishTyping();
		const auto& text = m_currentBuffer.m_strText;
		if (text != m_text || m_passwordChanged || m_kdfChanged || (m_documentPath.empty() && m_bTraitsChanged))
		{
			SaveCurrentDocument(text);
		}
		else ClearDraft();
		return 0;
	}

	LRESULT OnFileSaveAs(WORD, WORD, HWND, BOOL&)
	{
		CFileDialog dlg(FALSE, L"ln2", nullptr, OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR,
			L"LockNote (*.ln2)\0*.ln2\0LockNote (*.exe)\0*.exe\0UTF-8 (*.txt)\0*.txt\0Markdown (*.md)\0*.md\0", *this);
		if (dlg.DoModal() != IDOK)
		{
			return 0;
		}
		const std::wstring path = dlg.m_szFileName;
		const std::string name = wstring_to_utf8(path);
		FinishTyping();
		const auto& text = m_currentBuffer.m_strText;
		const bool modern = LockNote::Core::FileDocumentService::HasModernDocumentExtension(path);
		const bool plaintext = Utils::IsPlainTextPath(name);
		const bool executable = HasExtension(name, ".exe");
		if ((!modern && !plaintext && !executable) || _wcsicmp(path.c_str(), m_modulePath.c_str()) == 0 ||
			(!m_documentPath.empty() && _wcsicmp(path.c_str(), m_documentPath.c_str()) == 0))
		{
			Utils::ShowNoteMessage(*this, WSTR(IDS_SAVE_FAILED), MB_OK | MB_ICONERROR, ShouldUseDarkTheme());
			return 0;
		}
		if (plaintext && Utils::ShowNoteMessage(*this, WSTR(IDS_EXPORT_PLAINTEXT),
			MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING, ShouldUseDarkTheme()) != IDYES)
		{
			return 0;
		}

		std::string password;
		if (modern || (executable && !text.empty()))
		{
			password = GetNewPasswordDlg(*this, m_isDarkThemeApplied);
			if (password.empty())
			{
				return 0;
			}
		}
		const bool saved = modern
			? LockNote::Core::FileDocumentService::SaveModernDocument(path, text, password,
				LockNote::Core::ParseKdfModeValue(GetKdfMode())).succeeded
			: SaveTextToFile(name, text, password, nullptr, true);
		CryptoPP::SecureWipeBuffer(password.data(), password.size());
		if (!saved)
		{
			Utils::ShowNoteMessage(*this, WSTR(IDS_SAVE_FAILED), MB_OK | MB_ICONERROR, ShouldUseDarkTheme());
		}
		return 0;
	}

	LRESULT OnClose(UINT, WPARAM, LPARAM, BOOL& bHandled)
	{
		bHandled = TRUE;
		CaptureCurrentWindowSizeIfRestored();
		FinishTyping();
		const auto& text = m_currentBuffer.m_strText;
		if (m_text != text || m_passwordChanged || (m_kdfChanged && !m_password.empty()))
		{
			const int choice = Utils::ShowNoteMessage(*this, WSTR(IDS_SAVE_CHANGES), MB_YESNOCANCEL | MB_ICONQUESTION, ShouldUseDarkTheme());
			if (choice != IDNO && (choice != IDYES || !SaveCurrentDocument(text)))
			{
				return 0;
			}
		}
		else if (m_documentPath.empty() && m_bTraitsChanged && !m_password.empty() && !SaveCurrentDocument(text))
		{
			// A settings-only failure must not trap the user in an unclosable window.
			m_bTraitsChanged = false;
			return 0;
		}
		ClearDraft();
		SaveWindowSizeToRegistry();
		bHandled = FALSE;
		return 0;
	}

	LRESULT OnMove(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled)
	{
		if (m_isFindPanelOptionsPopupVisible)
		{
			LayoutMainControls();
		}
		bHandled = FALSE;
		return 0;
	}

	static void SetScaledFont(CFont& font, const wchar_t* face, int points, int dpi)
	{
		LOGFONTW lf{};
		lf.lfHeight = -MulDiv(points, dpi, 72);
		lf.lfWeight = FW_NORMAL;
		lf.lfCharSet = DEFAULT_CHARSET;
		lf.lfQuality = CLEARTYPE_QUALITY;
		wcsncpy_s(lf.lfFaceName, face, _TRUNCATE);
		CFont next;
		if (next.CreateFontIndirectW(&lf))
		{
			if (font.m_hFont)
				font.DeleteObject();
			font.Attach(next.Detach());
		}
	}

	void RebuildEditorFont(int dpi)
	{
		// Prefer a known monospace face to a system substitution on another computer.
		const auto face = utf8_to_wstring(m_strFontName);
		SetScaledFont(m_fontEdit, IsFontFaceAvailable(face.c_str()) ? face.c_str() : L"Consolas", m_nFontSize, dpi);
		if (m_view.m_hWnd && m_fontEdit.m_hFont)
		{
			m_view.SetFont(m_fontEdit);
			m_editorBaseMarginPx = MulDiv(20, dpi, 96);
			m_view.SetMargins(m_editorBaseMarginPx, m_editorBaseMarginPx);
			RefreshMarkdown(true);
		}
	}

	void RebuildScaledUiForDpi(const int dpi)
	{
		const int safeDpi = (std::max)(dpi, 96);
		m_nTopTitleBarHeight = MulDiv(44, safeDpi, 96);
		m_nTopMenuHeight = m_nTopTitleBarHeight;
		m_nTopBarHeight = m_nTopTitleBarHeight;

		const wchar_t* uiFontFace = IsFontFaceAvailable(L"Segoe UI Variable Text") ? L"Segoe UI Variable Text" : L"Segoe UI";
		const wchar_t* iconFace = IsFontFaceAvailable(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
		SetScaledFont(m_fontUi, uiFontFace, 9, safeDpi);
		SetScaledFont(m_fontToolbarIcons, iconFace, 11, safeDpi);
		SetScaledFont(m_fontTitleBarIcons, iconFace, 8, safeDpi);
		SetScaledFont(m_fontFindPanelText, uiFontFace, 11, safeDpi);
		SetScaledFont(m_fontFindPanelIcons, iconFace, 12, safeDpi);
		RebuildEditorFont(safeDpi);

		if (m_hWndStatusBar != nullptr && m_fontUi.m_hFont != nullptr)
		{
			::SendMessageW(m_hWndStatusBar, WM_SETFONT, reinterpret_cast<WPARAM>(static_cast<HFONT>(m_fontUi)), TRUE);
			::SendMessageW(m_hWndStatusBar, SB_SETMINHEIGHT, static_cast<WPARAM>(MulDiv(28, safeDpi, 96)), 0);
		}

		ApplyFindPanelFontsAndTexts();
		UpdateFindPanelButtonsEnabledState();
	}
	
	LRESULT OnSize(UINT, WPARAM wParam, LPARAM, BOOL& bHandled)
	{
		int m_nOldWindowSizeX = m_nWindowSizeX;
		int m_nOldWindowSizeY = m_nWindowSizeY;
		if (wParam == SIZE_RESTORED)
		{
			RECT rc{};
			GetWindowRect(&rc);
			m_nWindowSizeX = rc.right - rc.left;
			m_nWindowSizeY = rc.bottom - rc.top;
			ClampWindowSizeToCurrentWorkArea();
		}
		bHandled = TRUE;
		if (m_nWindowSizeX != m_nOldWindowSizeX || m_nWindowSizeY != m_nOldWindowSizeY)
		{
			// Window size is already persisted in the registry.
			UpdateStatusBar();
			if (wParam == SIZE_RESTORED)
			{
				SaveWindowSizeToRegistry();
			}
		}
		if (wParam != SIZE_MINIMIZED)
		{
			const UINT currentSizeType = static_cast<UINT>(wParam);
			if (currentSizeType != m_lastSizeMessageType)
			{
				m_lastSizeMessageType = currentSizeType;
				UpdateCustomChromeFrame();
			}
			LayoutMainControls();
		}
		else
		{
			m_lastSizeMessageType = static_cast<UINT>(wParam);
		}
		return 0;
	}

	LRESULT OnDpiChanged(UINT /*uMsg*/, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
	{
		const int dpiY = (std::max)(static_cast<int>(HIWORD(wParam)), 96);
		const RECT* suggestedRect = reinterpret_cast<const RECT*>(lParam);
		if (suggestedRect != nullptr)
		{
			::SetWindowPos(
				m_hWnd,
				nullptr,
				suggestedRect->left,
				suggestedRect->top,
				suggestedRect->right - suggestedRect->left,
				suggestedRect->bottom - suggestedRect->top,
				SWP_NOZORDER | SWP_NOACTIVATE);
			m_nWindowSizeX = suggestedRect->right - suggestedRect->left;
			m_nWindowSizeY = suggestedRect->bottom - suggestedRect->top;
		}

		RebuildScaledUiForDpi(dpiY);
		RefreshEditorTools();
		ApplyTheme();
		UpdateWindowFrameStyle();
		UpdateCustomChromeFrame();
		RefreshTopMenuLayout();
		LayoutMainControls();
		UpdateStatusBar();
		::RedrawWindow(m_hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE | RDW_ALLCHILDREN);

		bHandled = TRUE;
		return 0;
	}

	LRESULT OnActivateApp(UINT, WPARAM active, LPARAM, BOOL& handled)
	{
		if (!active && m_isFindPanelOptionsPopupVisible)
			SetFindPanelOptionsPopupVisible(false);
		handled = FALSE;
		return 0;
	}

	LRESULT OnActivate(UINT, WPARAM state, LPARAM, BOOL& bHandled)
	{
		if (LOWORD(state) == WA_INACTIVE) ResetPointerState();
		UpdateCustomChromeFrame();
		bHandled = FALSE;
		return 0;
	}

	LRESULT OnDestroy(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled)
	{
		DetachChromeResizeSubclass(m_view.m_hWnd);
		DetachChromeResizeSubclass(m_hWndStatusBar);
		CaptureCurrentWindowSizeIfRestored();
		SaveWindowSizeToRegistry();
		if (m_viewBackgroundBrush.m_hBrush)
		{
			m_viewBackgroundBrush.DeleteObject();
		}
		if (m_frameBackgroundBrush.m_hBrush)
		{
			m_frameBackgroundBrush.DeleteObject();
		}
		if (m_statusBarBackgroundBrush.m_hBrush)
		{
			m_statusBarBackgroundBrush.DeleteObject();
		}
		if (m_findPanelInputBrush.m_hBrush)
		{
			m_findPanelInputBrush.DeleteObject();
		}
		if (m_hFindPanelTooltip != nullptr && ::IsWindow(m_hFindPanelTooltip))
		{
			::DestroyWindow(m_hFindPanelTooltip);
			m_hFindPanelTooltip = nullptr;
			m_findPanelTooltipTexts.clear();
		}
		if (m_fontUi.m_hFont)
		{
			m_fontUi.DeleteObject();
		}
		if (m_fontToolbarIcons.m_hFont)
		{
			m_fontToolbarIcons.DeleteObject();
		}
		if (m_fontTitleBarIcons.m_hFont)
		{
			m_fontTitleBarIcons.DeleteObject();
		}
		if (m_fontFindPanelText.m_hFont)
		{
			m_fontFindPanelText.DeleteObject();
		}
		if (m_fontFindPanelIcons.m_hFont)
		{
			m_fontFindPanelIcons.DeleteObject();
		}
		if (m_hMainMenu != nullptr && ::GetMenu(m_hWnd) == nullptr)
		{
			::DestroyMenu(m_hMainMenu);
			m_hMainMenu = nullptr;
		}
		bHandled = FALSE;
		return 0;
	}

		LRESULT OnCreate(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/)
		{
			m_dwSearchFlags = FR_DOWN;
			// A saved note can later be emptied, but its original image is still mapped.
			m_cleanTemplate = m_moduleVersion && m_documentPath.empty() && m_password.empty() && m_text.empty();

			// Give even the initial WM_CTLCOLOR messages the selected palette.
			UpdateWindowFrameStyle();
			InitializeThemeColors();
			DragAcceptFiles(TRUE);

			m_hWndStatusBar = ::CreateWindowExW(
				0,
				STATUSCLASSNAMEW,
				nullptr,
				WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | CCS_BOTTOM | CCS_NODIVIDER,
				0,
				0,
				0,
				0,
				m_hWnd,
				reinterpret_cast<HMENU>(ATL_IDW_STATUS_BAR),
				_Module.GetModuleInstance(),
				nullptr);
			if (m_hWndStatusBar != nullptr)
			{
				NormalizeStatusBarStyles();
				ApplyStatusBarTheme();
				AttachChromeResizeSubclass(m_hWndStatusBar);
			}
			m_hMainMenu = ::GetMenu(m_hWnd);
			if (m_hMainMenu)
			{
				::SetMenu(m_hWnd, nullptr);
			}
			else
			{
				m_hMainMenu = ::LoadMenuW(_Module.GetResourceInstance(), MAKEINTRESOURCEW(IDR_MAINFRAME));
			}

			m_hWndClient = ::CreateWindowExW(0, MSFTEDIT_CLASS, L"",
				WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | WS_VSCROLL |
				ES_AUTOVSCROLL | ES_MULTILINE | ES_NOHIDESEL | ES_NOOLEDRAGDROP, 0, 0, 0, 0, m_hWnd,
				reinterpret_cast<HMENU>(IDC_NOTE_EDITOR), _Module.GetModuleInstance(), nullptr);
			if (!m_hWndClient) return -1;
			m_view.Attach(m_hWndClient);
			AttachChromeResizeSubclass(m_view);
			::SendMessageW(m_view, EM_EXLIMITTEXT, 0, LockNote::Core::CryptoService::MaxSupportedPlaintextBytes());
			::SendMessageW(m_view, EM_SETUNDOLIMIT, 0, 0);
			::SendMessageW(m_view, EM_AUTOURLDETECT, FALSE, 0);
			::SendMessageW(m_view, EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE);

			const int dpi = static_cast<int>(GetWindowDpiValue(m_hWnd));
			if (!m_hasPreparedInitialWindowSize)
			{
				if (m_nWindowSizeX == DEFAULT_WIDTH && m_nWindowSizeY == DEFAULT_HEIGHT)
				{
					m_nWindowSizeX = MulDiv(m_nWindowSizeX, dpi, 96);
					m_nWindowSizeY = MulDiv(m_nWindowSizeY, dpi, 96);
				}
				m_hasLoadedPersistedWindowSize = LoadWindowSizeFromRegistry();
			}
			ClampWindowSizeToCurrentWorkArea();
			m_hasPreparedInitialWindowSize = true;
			EnsureFindPanelControlsCreated();
			RebuildScaledUiForDpi(dpi);
			if (!m_isWordWrapEnabled)
			{
				m_isWordWrapEnabled = true;
				SetWordWrapEnabled(false);
			}
			UpdateFindPanelVisibility();

			if (m_restored || !m_text.empty())
			{
				if (!SetViewTextWithoutTracking(m_restored ? *m_restored : m_text))
				{
					Utils::ShowNoteMessage(*this, WSTR(IDS_OPEN_FAILED), MB_OK | MB_ICONERROR, ShouldUseDarkTheme());
					return -1;
				}
			}

			const auto& path = m_documentPath.empty() ? m_modulePath : m_documentPath;
			m_topBarTitleText = path.substr(path.find_last_of(L"\\/") + 1);
			SetWindowTextW(m_topBarTitleText.c_str());

			// register object for message filtering and idle updates
			CMessageLoop* pLoop = _Module.GetMessageLoop();
			ATLASSERT(pLoop != NULL);
			pLoop->AddMessageFilter(this);
			pLoop->AddIdleHandler(this);

			m_currentBuffer.m_strText = GetText();
			m_view.GetSel(m_currentBuffer.m_nStartChar, m_currentBuffer.m_nEndChar);
			m_view.SetModify(m_restored.has_value());
			if (m_restored)
			{
				CryptoPP::SecureWipeBuffer(m_restored->data(), m_restored->size());
				m_restored.reset();
			}

			UpdateControlItemTexts();
			CheckLanguage(static_cast<WORD>(m_nLanguage));
			ApplyThemeToWindows();
			UpdateCustomChromeFrame();
			SetWindowPos(NULL, 0, 0, m_nWindowSizeX, m_nWindowSizeY, SWP_NOZORDER | SWP_NOMOVE | SWP_FRAMECHANGED);
			CenterWindow();
			LayoutMainControls();

			m_view.SetFocus();

			m_view.SetSel(0, 0);

			RefreshTopMenuLayout();
			InvalidateTopBar();

			UpdateStatusBar();
			::RedrawWindow(m_hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE | RDW_ALLCHILDREN);

			return 0;
		}

	void UpdateControlItemTexts()
	{
		// convert menus and menu items from utf-8 to unicode
		m_editorHint = WSTR(IDS_WELCOME);
		m_statsFormat = WSTR(IDS_STATUSBAR_STATS);
		m_view.Invalidate();
		ChangeMenuText(0, WSTR(IDS_MENU_FILE));
		ChangeMenuText(1, WSTR(IDS_MENU_EDIT));
		ChangeMenuText(2, WSTR(IDS_MENU_VIEW));
		ChangeMenuText(3, WSTR(IDS_MENU_HELP));
		ChangeSubMenuText(2, 0, WSTR(IDS_MENU_FONT));
		ChangeSubMenuText(2, 1, WSTR(IDS_MENU_FONT_SIZE));
		ChangeSubMenuText(2, 2, WSTR(IDS_MENU_LANGUAGE));
		ChangeMenuItemText(ID_FILE_OPEN, WSTR(IDS_OPEN_DOCUMENT));
		ChangeMenuItemText(ID_FILE_UPGRADE, WSTR(IDS_UPGRADE_MENU));
		ChangeMenuItemText(ID_FILE_SAVE, WSTR(IDS_SAVE_DOCUMENT));
		ChangeMenuItemText(ID_FILE_SAVE_AS, WSTR(IDS_MENUITEM_SAVEAS));
		ChangeMenuItemText(ID_FILE_CHANGEPASSWORD, WSTR(IDS_CHANGE_PASSWORD));
		ChangeMenuItemText(ID_APP_EXIT, WSTR(IDS_MENUITEM_QUIT));
		ChangeMenuItemText(ID_MENU_EDIT, WSTR(IDS_MENU_EDIT));
		ChangeMenuItemText(ID_EDIT_UNDO, WSTR(IDS_MENUITEM_UNDO));
		ChangeMenuItemText(ID_EDIT_CUT, WSTR(IDS_MENUITEM_CUT));
		ChangeMenuItemText(ID_EDIT_COPY, WSTR(IDS_MENUITEM_COPY));
		ChangeMenuItemText(ID_EDIT_PASTE, WSTR(IDS_MENUITEM_PASTE));
		ChangeMenuItemText(ID_EDIT_FIND, WSTR(IDS_MENUITEM_FIND));
		ChangeMenuItemText(ID_EDIT_FINDNEXT, WSTR(IDS_MENUITEM_FINDNEXT));
		ChangeMenuItemText(ID_EDIT_SELECT_ALL, WSTR(IDS_MENUITEM_SELECT_ALL));
		ChangeMenuItemText(ID_MENU_VIEW, WSTR(IDS_MENU_VIEW));
		ChangeMenuItemText(ID_MENU_FONT, WSTR(IDS_MENU_FONT));
		ChangeMenuItemText(ID_MENU_FONT_SIZE, WSTR(IDS_MENU_FONT_SIZE));
		ChangeMenuItemText(ID_MENU_HELP, WSTR(IDS_MENU_HELP));
		ChangeMenuItemText(ID_APP_ABOUT, WSTR(IDS_ABOUT_TITLE));
		ConfigureThemeMenu();
		ConfigureEditorMenus();
		UpdateThemeMenuChecks();
		ChangeMenuText(4, GetEncryptionMenuCaption());
		ChangeMenuItemText(ID_ENCRYPTION_SCRYPT, GetEncryptionModernCaption());
		ChangeMenuItemText(ID_ENCRYPTION_PBKDF2, GetEncryptionCompatibilityCaption());
		UpdateEncryptionMenuChecks();
		ApplyFindPanelFontsAndTexts();
		UpdateFindPanelButtonsEnabledState();
		RefreshTopMenuLayout();
	}

	void ConfigureEditorMenus()
	{
		const auto menu = GetMainMenuHandle();
		const auto edit = ::GetSubMenu(menu, 1);
		const auto view = ::GetSubMenu(menu, 2);
		if (!edit || !view) return;
		// Refresh on language changes without adding duplicate commands or separators.
		auto put = [](HMENU popup, UINT command, const std::wstring& label, UINT before = UINT_MAX)
		{
			::RemoveMenu(popup, command, MF_BYCOMMAND);
			if (before == UINT_MAX) ::AppendMenuW(popup, MF_STRING, command, label.c_str());
			else ::InsertMenuW(popup, before, MF_BYCOMMAND | MF_STRING, command, label.c_str());
		};
		::RemoveMenu(edit, ID_NOTE_REDO, MF_BYCOMMAND);
		::InsertMenuW(edit, 1, MF_BYPOSITION | MF_STRING, ID_NOTE_REDO, (WSTR(IDS_NOTE_REDO) + L"\tCtrl+Y").c_str());
		put(edit, ID_EDIT_FINDPREVIOUS, GetFindPreviousMenuCaption(), ID_EDIT_FINDNEXT);
		put(edit, ID_EDIT_REPLACE_PANEL, GetReplaceMenuCaption(), ID_EDIT_SELECT_ALL);
		put(edit, ID_NOTE_GOTO, WSTR(IDS_NOTE_GOTO) + L"\tCtrl+G", ID_EDIT_SELECT_ALL);
		put(edit, ID_NOTE_DATE, WSTR(IDS_NOTE_DATE) + L"\tF5");
		put(edit, ID_MD_HEADINGS, WSTR(IDS_MD_HEADING));
		put(edit, ID_MD_LISTS, WSTR(IDS_MD_LISTS));
		put(edit, ID_MD_TABLE, WSTR(IDS_MD_TABLE));
		put(view, ID_MD_BAR, WSTR(IDS_SETTINGS_TOOLBAR));
		put(view, ID_NOTE_WRAP, WSTR(IDS_NOTE_WRAP));
		put(view, ID_NOTE_ZOOM_IN, WSTR(IDS_NOTE_ZOOM_IN) + L"\tCtrl++");
		put(view, ID_NOTE_ZOOM_OUT, WSTR(IDS_NOTE_ZOOM_OUT) + L"\tCtrl+-");
		put(view, ID_NOTE_ZOOM_RESET, WSTR(IDS_NOTE_ZOOM_RESET) + L"\tCtrl+0");
		put(view, ID_NOTE_SETTINGS, WSTR(IDS_NOTE_SETTINGS) + L"\tCtrl+,");
	}

	void ConfigureThemeMenu()
	{
		HMENU hMenu = GetMainMenuHandle();
		if (hMenu == nullptr)
		{
			return;
		}

		HMENU hViewMenu = ::GetSubMenu(hMenu, 2);
		if (hViewMenu == nullptr)
		{
			return;
		}

		for (int pos = ::GetMenuItemCount(hViewMenu) - 1; pos >= 0; --pos)
		{
			HMENU child = ::GetSubMenu(hViewMenu, pos);
			if (child && ::GetMenuItemID(child, 0) == ID_THEME_SYSTEM)
				::DeleteMenu(hViewMenu, pos, MF_BYPOSITION);
		}

		HMENU hThemeMenu = ::CreatePopupMenu();
		if (hThemeMenu == nullptr)
		{
			return;
		}

		const std::wstring systemCaption = GetThemeSystemCaption();
		const std::wstring lightCaption = GetThemeLightCaption();
		const std::wstring darkCaption = GetThemeDarkCaption();
		const std::wstring themeCaption = GetThemeMenuCaption();
		::AppendMenuW(hThemeMenu, MF_STRING, ID_THEME_SYSTEM, systemCaption.c_str());
		::AppendMenuW(hThemeMenu, MF_STRING, ID_THEME_LIGHT, lightCaption.c_str());
		::AppendMenuW(hThemeMenu, MF_STRING, ID_THEME_DARK, darkCaption.c_str());
		::AppendMenuW(hViewMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(hThemeMenu), themeCaption.c_str());
	}

	void UpdateEncryptionMenuChecks()
	{
		HMENU hMenu = GetMainMenuHandle();
		if (hMenu == nullptr)
		{
			return;
		}

		CMenuHandle menu(hMenu);
		menu.CheckMenuItem(
			ID_ENCRYPTION_SCRYPT,
			MF_BYCOMMAND | (m_kdfMode == AESLayer::KdfMode::Scrypt ? MF_CHECKED : MF_UNCHECKED));
		menu.CheckMenuItem(
			ID_ENCRYPTION_PBKDF2,
			MF_BYCOMMAND | (m_kdfMode == AESLayer::KdfMode::Pbkdf2Sha256 ? MF_CHECKED : MF_UNCHECKED));
	}

	// change the text of the given menu
	void ChangeMenuText(const UINT& menupos, const std::wstring& strNewText)
	{
		HMENU hMenu = GetMainMenuHandle();
		if (hMenu == nullptr)
		{
			return;
		}

		MENUITEMINFOW mii{ sizeof(mii) };
		mii.fMask = MIIM_STRING;
		mii.dwTypeData = const_cast<LPWSTR>(strNewText.c_str());
		SetMenuItemInfoW(hMenu, menupos, TRUE, &mii);
	}

	// change the text of the given menu's submenu
	void ChangeSubMenuText(const UINT& menupos, const UINT& submenupos, const std::wstring& strNewText)
	{
		HMENU hMenu = GetMainMenuHandle();
		if (hMenu == nullptr)
		{
			return;
		}
		HMENU hSubMenu = GetSubMenu(hMenu, menupos);
		if (hSubMenu == nullptr)
		{
			return;
		}

		MENUITEMINFOW mii{ sizeof(mii) };
		mii.fMask = MIIM_STRING;
		mii.dwTypeData = const_cast<LPWSTR>(strNewText.c_str());
		SetMenuItemInfoW(hSubMenu, submenupos, TRUE, &mii);
	}

	// change the text of the given menu item
	void ChangeMenuItemText(const UINT& id, const std::wstring& strNewText)
	{
		HMENU hMenu = GetMainMenuHandle();
		if (hMenu == nullptr)
		{
			return;
		}

		MENUITEMINFOW mii{ sizeof(mii) };
		mii.fMask = MIIM_STRING;
		mii.dwTypeData = const_cast<LPWSTR>(strNewText.c_str());
		SetMenuItemInfoW(hMenu, id, FALSE, &mii);
	}

	HWND ActiveTextControl() const
	{
		const HWND focus = ::GetFocus();
		if (focus && (focus == m_hFindPanelFindEdit || focus == m_hFindPanelReplaceEdit)) return focus;
		return m_view.m_hWnd;
	}

	LRESULT OnEditCopy(WORD, WORD, HWND, BOOL&)
	{
		return ::SendMessageW(ActiveTextControl(), WM_COPY, 0, 0);
	}

	LRESULT OnEditCut(WORD, WORD, HWND, BOOL&)
	{
		return ::SendMessageW(ActiveTextControl(), WM_CUT, 0, 0);
	}

	LRESULT OnEditPaste(WORD, WORD, HWND, BOOL&)
	{
		return ::SendMessageW(ActiveTextControl(), WM_PASTE, 0, 0);
	}

	bool CanUndoNote() const
	{
		const auto control = ActiveTextControl();
		if (control != m_view.m_hWnd) return ::SendMessageW(control, EM_CANUNDO, 0, 0) != FALSE;
		return !m_composing && !m_undo.empty();
	}

	bool CanRedoNote() const
	{
		return ActiveTextControl() == m_view.m_hWnd && !m_composing && !m_redo.empty();
	}

	void RestoreHistory(History& from, History& to)
	{
		if (m_composing || from.empty()) return;
		FinishTyping();
		if (from.empty()) return; // A typing burst may have made no net change.
		auto& snapshot = from.back();
		if (!SetViewTextWithoutTracking(snapshot.m_strText, &snapshot))
		{
			// A failed text stream may have partially replaced the document.
			SetViewTextWithoutTracking(m_currentBuffer.m_strText, &m_currentBuffer);
			m_view.SetModify(m_currentBuffer.m_strText != m_text);
			Utils::ShowNoteMessage(*this, WSTR(IDS_OPEN_FAILED), MB_OK | MB_ICONERROR, ShouldUseDarkTheme());
			return;
		}
		m_historyBytes -= snapshot.m_strText.size();
		m_currentBuffer.Swap(snapshot);
		to.splice(to.end(), from, std::prev(from.end()));
		TrimHistoryAfterAdding(snapshot.m_strText.size());
		m_view.SetModify(m_currentBuffer.m_strText != m_text);
		ScheduleDraft();
		if (m_isFindPanelVisible) UpdateFindPanelMatchStats(std::wstring::npos);
		UpdateStatusBar();
	}

	LRESULT OnEditUndo(WORD, WORD, HWND, BOOL&)
	{
		const auto control = ActiveTextControl();
		if (control != m_view.m_hWnd) return ::SendMessageW(control, WM_UNDO, 0, 0);
		RestoreHistory(m_undo, m_redo);
		return 0;
	}

	LRESULT OnEditRedo(WORD, WORD, HWND, BOOL&)
	{
		if (CanRedoNote()) RestoreHistory(m_redo, m_undo);
		return 0;
	}

	std::wstring GetControlText(HWND hWndControl) const
	{
		if (hWndControl == nullptr || !::IsWindow(hWndControl))
		{
			return std::wstring{};
		}

		const int textLength = ::GetWindowTextLengthW(hWndControl);
		if (textLength <= 0)
		{
			return std::wstring{};
		}

		std::wstring text(static_cast<size_t>(textLength) + 1, L'\0');
		::GetWindowTextW(hWndControl, text.data(), textLength + 1);
		if (!text.empty() && text.back() == L'\0')
		{
			text.pop_back();
		}
		return text;
	}

	static std::wstring ToLowerWide(std::wstring value)
	{
		// Preserve UTF-16 offsets so search results map directly to editor selections.
		if (!value.empty())
		{
			::CharLowerBuffW(value.data(), static_cast<DWORD>(value.size()));
		}
		return value;
	}

	void SyncSearchTextFromFindPanel()
	{
		if (m_hFindPanelFindEdit == nullptr)
		{
			return;
		}
		m_strSearchString = wstring_to_utf8(GetControlText(m_hFindPanelFindEdit));
		UpdateFindPanelMatchStats(std::wstring::npos);
	}

	void UpdateFindPanelMatchStatusLabel()
	{
		UpdateFindPanelButtonsEnabledState();
		if (m_hFindPanelStatusLabel == nullptr)
		{
			return;
		}
		std::wstring status;
		if (!m_strSearchString.empty())
		{
			if (m_findPanelMatchCount == 0)
			{
				status = WSTR(IDS_FIND_STATUS_NO_MATCHES);
			}
			else
			{
				std::array<wchar_t, 64> buffer{};
				const std::wstring format = WSTR(IDS_FIND_STATUS_COUNT);
				const int currentIndex = static_cast<int>((std::max)(m_findPanelMatchIndex, static_cast<size_t>(1)));
				swprintf_s(buffer.data(), buffer.size(), format.empty() ? L"%d/%d" : format.c_str(), currentIndex, static_cast<int>(m_findPanelMatchCount));
				status = buffer.data();
			}
		}
		::SetWindowTextW(m_hFindPanelStatusLabel, status.c_str());
		::InvalidateRect(m_hFindPanelStatusLabel, nullptr, TRUE);
	}

	void UpdateFindPanelMatchStats(const size_t selectedStart)
	{
		m_findPanelMatchIndex = 0;
		m_findPanelMatchCount = 0;
		const std::wstring findText = utf8_to_wstring(m_strSearchString);
		if (findText.empty())
		{
			UpdateFindPanelMatchStatusLabel();
			return;
		}

		auto lookupDocument = LockNote::EditorText(m_view);
		auto lookupFind = findText;
		if (!(m_dwSearchFlags & FR_MATCHCASE))
		{
			lookupDocument = ToLowerWide(std::move(lookupDocument));
			lookupFind = ToLowerWide(std::move(lookupFind));
		}

		size_t pos = 0;
		while (true)
		{
			const size_t hit = lookupDocument.find(lookupFind, pos);
			if (hit == std::wstring::npos)
			{
				break;
			}
			++m_findPanelMatchCount;
			if (hit == selectedStart)
			{
				m_findPanelMatchIndex = m_findPanelMatchCount;
			}
			pos = hit + (std::max)(lookupFind.size(), static_cast<size_t>(1));
		}
		if (m_findPanelMatchCount > 0 && m_findPanelMatchIndex == 0)
		{
			m_findPanelMatchIndex = 1;
		}
		UpdateFindPanelMatchStatusLabel();
	}

	void SetFindPanelVisible(const bool visible)
	{
		if (!visible)
		{
			m_isFindPanelOptionsPopupVisible = false;
			m_isReplacePanelVisible = false;
			UpdateHotFindPanelButton(nullptr);
		}
		m_isFindPanelVisible = visible;
		LayoutMainControls();
		if (m_hFindPanelBackgroundHost != nullptr && ::IsWindow(m_hFindPanelBackgroundHost))
		{
			::RedrawWindow(
				m_hFindPanelBackgroundHost,
				nullptr,
				nullptr,
				RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE | RDW_ALLCHILDREN);
		}
	}

	void SetFindPanelOptionsPopupVisible(bool visible)
	{
		if (visible && (!m_isFindPanelVisible || m_hFindPanelOptionsButton == nullptr || !::IsWindow(m_hFindPanelOptionsButton)))
		{
			visible = false;
		}
		if (m_isFindPanelOptionsPopupVisible == visible)
		{
			if (visible)
			{
				LayoutMainControls();
			}
			return;
		}

		m_isFindPanelOptionsPopupVisible = visible;
		if (!visible && IsFindPanelOptionsPopupMessageTarget(m_hHotFindPanelButton))
		{
			UpdateHotFindPanelButton(nullptr);
		}
		LayoutMainControls();
		if (visible && m_hFindPanelOptionsPopup != nullptr && ::IsWindow(m_hFindPanelOptionsPopup))
		{
			::RedrawWindow(
				m_hFindPanelOptionsPopup,
				nullptr,
				nullptr,
				RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE | RDW_ALLCHILDREN);
		}
	}

	void FocusFindPanelEdit(const bool selectAll)
	{
		if (m_hFindPanelFindEdit == nullptr || !::IsWindow(m_hFindPanelFindEdit))
		{
			return;
		}
		::SetFocus(m_hFindPanelFindEdit);
		if (selectAll)
		{
			::SendMessageW(m_hFindPanelFindEdit, EM_SETSEL, 0, -1);
		}
	}

	void ShowFindPanelOptionsMenu()
	{
		const bool showPopup = !m_isFindPanelOptionsPopupVisible;
		SetFindPanelOptionsPopupVisible(showPopup);
		if (showPopup && m_findKeyboardFocus)
			::SetFocus(m_hFindPanelOptionMatchCaseButton);
		else if (!showPopup)
			FocusFindPanelEdit(false);
	}

	std::wstring GetSelectedEditorText() const
	{
		int selStart = 0;
		int selEnd = 0;
		m_view.GetSel(selStart, selEnd);
		if (selEnd <= selStart)
		{
			return std::wstring{};
		}

		std::wstring text(static_cast<size_t>(selEnd - selStart) + 1, L'\0');
		TEXTRANGEW selected{ {selStart, selEnd}, text.data() };
		const auto copied = ::SendMessageW(m_view, EM_GETTEXTRANGE, 0, reinterpret_cast<LPARAM>(&selected));
		text.resize(static_cast<size_t>(copied));
		return text;
	}

	bool IsSelectionEqualToSearch(const std::wstring& searchText) const
	{
		if (searchText.empty())
		{
			return false;
		}

		std::wstring selected = GetSelectedEditorText();
		if (selected.empty())
		{
			return false;
		}
		if (m_dwSearchFlags & FR_MATCHCASE)
		{
			return selected == searchText;
		}
		return ToLowerWide(selected) == ToLowerWide(searchText);
	}

	bool ReplaceCurrentSelection()
	{
		SyncSearchTextFromFindPanel();
		const std::wstring findText = utf8_to_wstring(m_strSearchString);
		if (findText.empty())
		{
			return false;
		}

		if (!IsSelectionEqualToSearch(findText))
		{
			m_dwSearchFlags |= FR_DOWN;
			FindNext();
			if (!IsSelectionEqualToSearch(findText))
			{
				return false;
			}
		}

		const std::wstring replaceText = GetControlText(m_hFindPanelReplaceEdit);
		m_view.ReplaceSel(replaceText.c_str(), TRUE);
		return true;
	}

	void ReplaceAllSelections()
	{
		SyncSearchTextFromFindPanel();
		const std::wstring findText = utf8_to_wstring(m_strSearchString);
		const std::wstring replaceText = GetControlText(m_hFindPanelReplaceEdit);
		if (findText.empty())
		{
			return;
		}

		const auto document = LockNote::EditorText(m_view);
		const bool matchCase = (m_dwSearchFlags & FR_MATCHCASE) != 0;
		const std::wstring folded = matchCase ? std::wstring{} : ToLowerWide(document);
		const auto& lookup = matchCase ? document : folded;
		const auto needle = matchCase ? findText : ToLowerWide(findText);

		// Build the result once. Repeated in-place replacement shifts a large
		// document on every match, and can truncate the result at the EDIT limit.
		std::wstring result;
		size_t pos = 0;
		const auto limit = LockNote::Core::CryptoService::MaxSupportedPlaintextBytes();
		for (auto hit = lookup.find(needle); hit != std::wstring::npos; hit = lookup.find(needle, pos))
		{
			if (result.size() + hit - pos + replaceText.size() > limit)
			{
				Utils::ShowNoteMessage(*this, WSTR(IDS_SAVE_FAILED), MB_OK | MB_ICONERROR, ShouldUseDarkTheme());
				return;
			}
			result.append(document, pos, hit - pos);
			result.append(replaceText);
			pos = hit + needle.size();
		}
		if (pos)
		{
			result.append(document, pos);
			if (!LockNote::Text::LineEndings(m_text).fits(result, limit))
			{
				Utils::ShowNoteMessage(*this, WSTR(IDS_SAVE_FAILED), MB_OK | MB_ICONERROR, ShouldUseDarkTheme());
				return;
			}
			FinishTyping();
			ApplyEditorEdit(0, static_cast<long>(document.size()), result, {0, 0}, result.size());
			CryptoPP::SecureWipeBuffer(result.data(), result.size());
		}
		UpdateFindPanelMatchStats(std::wstring::npos);
	}

	LRESULT OnEditFind(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		SetFindPanelVisible(true);
		ApplyFindPanelFontsAndTexts();
		std::wstring initialText = GetSelectedEditorText();
		if (initialText.find_first_of(L"\r\n") != std::wstring::npos)
		{
			initialText.clear();
		}
		if (initialText.empty())
		{
			initialText = utf8_to_wstring(m_strSearchString);
		}
		if (m_hFindPanelFindEdit != nullptr && !initialText.empty())
		{
			::SetWindowTextW(m_hFindPanelFindEdit, initialText.c_str());
			SyncSearchTextFromFindPanel();
		}
		FocusFindPanelEdit(true);
		return 0;
	}

	void FindNext()
	{
		int nBegin = 0;
		int nEnd = 0;
		auto wtext = LockNote::EditorText(m_view);
		std::wstring wsearchtext = utf8_to_wstring(m_strSearchString);
		if (wsearchtext.empty())
		{
			m_findPanelMatchIndex = 0;
			m_findPanelMatchCount = 0;
			UpdateFindPanelMatchStatusLabel();
			FocusFindPanelEdit(false);
			return;
		}
		if (!(m_dwSearchFlags & FR_MATCHCASE))
		{
			wtext = ToLowerWide(std::move(wtext));
			wsearchtext = ToLowerWide(std::move(wsearchtext));
		}
		m_view.GetSel(nBegin, nEnd);

		size_t nIndex = std::wstring::npos;
		if (!(m_dwSearchFlags & FR_DOWN))
		{
			const size_t lookupPos = nBegin > 0 ? static_cast<size_t>(nBegin - 1) : std::wstring::npos;
			nIndex = nBegin > 0 ? wtext.rfind(wsearchtext, lookupPos) : std::wstring::npos;
			if (nIndex == std::wstring::npos && m_isFindWrapEnabled)
			{
				nIndex = wtext.rfind(wsearchtext);
			}
		}
		else
		{
			nIndex = wtext.find(wsearchtext, static_cast<size_t>(nEnd));
			if (nIndex == std::wstring::npos && m_isFindWrapEnabled)
			{
				nIndex = wtext.find(wsearchtext, 0);
			}
		}
		if (nIndex != std::wstring::npos)
		{
			m_view.SetSel(static_cast<int>(nIndex), static_cast<int>(nIndex + wsearchtext.size()));
			UpdateStatusBar();
			UpdateFindPanelMatchStats(nIndex);
		}
		else
		{
			// Reaching the final match without wrapping does not disable Previous.
			UpdateFindPanelMatchStats(static_cast<size_t>(nBegin));
			if (!m_isFindPanelVisible)
			{
				char szErrorMessage[MAX_PATH] = "";
				sprintf_s(szErrorMessage, MAX_PATH, STR(IDS_FIND_NOT_FOUND).c_str(), m_strSearchString.c_str());
				Utils::ShowNoteMessage(*this, utf8_to_wstring(szErrorMessage).c_str(), MB_OK | MB_ICONWARNING, ShouldUseDarkTheme());
			}
			FocusFindPanelEdit(false);
		}
	}

	LRESULT OnEditFindNext(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		if (!m_isFindPanelVisible)
		{
			BOOL bHandled = FALSE;
			OnEditFind(0, 0, NULL, bHandled);
		}
		m_dwSearchFlags |= FR_DOWN;
		FindNext();
		return 0;
	}

	LRESULT OnEditFindPrevious(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		if (!m_isFindPanelVisible)
		{
			BOOL bHandled = FALSE;
			OnEditFind(0, 0, NULL, bHandled);
		}
		m_dwSearchFlags &= ~FR_DOWN;
		FindNext();
		return 0;
	}

	LRESULT OnEditReplace(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		SetFindPanelVisible(true);
		m_isReplacePanelVisible = true;
		SyncSearchTextFromFindPanel();
		ApplyFindPanelFontsAndTexts();
		UpdateFindPanelVisibility();
		LayoutMainControls();
		FocusFindPanelEdit(true);
		return 0;
	}

	LRESULT OnViewCommandPalette(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		ShowCommandPalette();
		return 0;
	}

	LRESULT OnFindPanelFindTextChange(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		SyncSearchTextFromFindPanel();
		return 0;
	}

	LRESULT OnFindPanelEditFocusChange(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		if (m_hFindPanelBackgroundHost != nullptr && ::IsWindow(m_hFindPanelBackgroundHost))
		{
			::RedrawWindow(
				m_hFindPanelBackgroundHost,
				nullptr,
				nullptr,
				RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE);
		}
		return 0;
	}

	LRESULT OnFindPanelFindNext(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		m_dwSearchFlags |= FR_DOWN;
		FindNext();
		return 0;
	}

	LRESULT OnFindPanelFindPrev(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		m_dwSearchFlags &= ~FR_DOWN;
		FindNext();
		return 0;
	}

	LRESULT OnFindPanelToggleReplace(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		m_isReplacePanelVisible = !m_isReplacePanelVisible;
		ApplyFindPanelFontsAndTexts();
		LayoutMainControls();
		if (m_isReplacePanelVisible && m_hFindPanelReplaceEdit != nullptr)
		{
			::SetFocus(m_hFindPanelReplaceEdit);
		}
		else
		{
			FocusFindPanelEdit(false);
		}
		return 0;
	}

	LRESULT OnFindPanelOptions(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		ShowFindPanelOptionsMenu();
		return 0;
	}

	LRESULT OnFindPanelToggleMatchCase(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		m_dwSearchFlags ^= FR_MATCHCASE;
		UpdateFindPanelMatchStats(std::wstring::npos);
		if (m_hFindPanelOptionMatchCaseButton != nullptr)
		{
			::InvalidateRect(m_hFindPanelOptionMatchCaseButton, nullptr, FALSE);
		}
		return 0;
	}

	LRESULT OnFindPanelToggleWrap(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		m_isFindWrapEnabled = !m_isFindWrapEnabled;
		UpdateFindPanelMatchStats(std::wstring::npos);
		if (m_hFindPanelOptionWrapButton != nullptr)
		{
			::InvalidateRect(m_hFindPanelOptionWrapButton, nullptr, FALSE);
		}
		return 0;
	}

	LRESULT OnFindPanelClose(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		SetFindPanelVisible(false);
		m_view.SetFocus();
		return 0;
	}

	LRESULT OnFindPanelReplaceOne(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		if (ReplaceCurrentSelection())
		{
			m_dwSearchFlags |= FR_DOWN;
			FindNext();
		}
		return 0;
	}

	LRESULT OnFindPanelReplaceAll(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		ReplaceAllSelections();
		return 0;
	}

	LRESULT OnEditSelectAll(WORD, WORD, HWND, BOOL&)
	{
		return ::SendMessageW(ActiveTextControl(), EM_SETSEL, 0, -1);
	}

	LRESULT OnFileExit(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		PostMessage(WM_CLOSE);
		return 0;
	}

	LRESULT OnChange(WORD /*wNotifyCode*/, WORD /*wID*/, HWND hWndCtl, BOOL& /*bHandled*/)
	{
		if (hWndCtl != m_view.m_hWnd || m_ignoreEditNotifications)
		{
			return 0;
		}

		if (!m_typing)
		{
			for (const auto& entry : m_redo) m_historyBytes -= entry.m_strText.size();
			m_redo.clear();
			m_currentBuffer.Swap(m_undo.emplace_back());
			TrimHistoryAfterAdding(m_undo.back().m_strText.size());
			m_typing = true;
		}
		m_view.SetModify(TRUE);
		ScheduleDraft();
		m_markdownChanged = true;
		if (!m_composing) ::SetTimer(m_hWnd, kMarkdownTimer, 80, nullptr);
		if (!::SetTimer(m_hWnd, kUndoTimer, kTypingPauseMs, nullptr))
		{
			FinishTyping();
		}
		UpdateStatusBar();

		return 0;
	}

		LRESULT OnFileChangePassword(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
		{
			if (!m_password.empty())
			{
				std::string strOldPassword = GetPasswordDlg(*this, m_isDarkThemeApplied);
				if (strOldPassword.empty())
				{
					return 0;
				}
				if (!Utils::ConstantTimeEquals(strOldPassword, m_password))
				{
					Utils::ShowNoteMessage(*this, WSTR(IDS_INVALID_PASSWORD), MB_OK | MB_ICONERROR, ShouldUseDarkTheme());
					return 0;
				}
			}

		std::string strNewPassword = GetNewPasswordDlg(*this, m_isDarkThemeApplied);
		if (strNewPassword.empty())
		{
			return 0;
		}

		CryptoPP::SecureWipeBuffer(m_password.data(), m_password.size());
		m_password = std::move(strNewPassword);
		m_passwordChanged = true;
		UpdateStatusBar();
		Utils::ShowNoteMessage(*this, WSTR(IDS_PASSWORD_CHANGED), MB_OK | MB_ICONINFORMATION, ShouldUseDarkTheme());
		return 0;
	}

	LRESULT OnAppAbout(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		CAboutDlg dlg;
		dlg.SetUseDarkTheme(m_isDarkThemeApplied);
		dlg.DoModal();
		return 0;
	}

	LRESULT OnSetEncryptionMode(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		const AESLayer::KdfMode oldMode = m_kdfMode;
		m_kdfMode = (wID == ID_ENCRYPTION_PBKDF2)
			? AESLayer::KdfMode::Pbkdf2Sha256
			: AESLayer::KdfMode::Scrypt;

		if (m_kdfMode != oldMode)
		{
			m_kdfChanged = true;
			UpdateStatusBar();
			m_bTraitsChanged = true;
		}
		UpdateEncryptionMenuChecks();
		return 0;
	}
};

