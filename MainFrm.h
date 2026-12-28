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

inline constexpr const char* DEFAULT_FONT_NAME = NAME_FONT_CONSOLAS;
constexpr unsigned int DEFAULT_FONT_SIZE = 12;
constexpr unsigned int DEFAULT_WIDTH = 650;
constexpr unsigned int DEFAULT_HEIGHT = 500;

#ifndef chx1
#define chx1 0x0410
#define chx2 0x0411
#define rad1 0x0420
#define rad2 0x0421
#endif

#ifndef ECM_FIRST
#define ECM_FIRST 0x1500
#endif

#ifndef EM_SETCUEBANNER
#define EM_SETCUEBANNER (ECM_FIRST + 1)
#endif

inline const UINT UWM_FINDMSGSTRING = CFindReplaceDialog::GetFindReplaceMsg();

enum class ThemeMode : int
{
	System = 0,
	Light = 1,
	Dark = 2
};

struct CommandPaletteItem
{
	UINT m_commandId{ 0 };
	std::wstring m_caption;
	std::wstring m_keywords;
};

class CCommandPaletteDlg : public CDialogImpl<CCommandPaletteDlg>
{
public:
	enum { IDD = IDD_COMMAND_PALETTE };

	std::vector<CommandPaletteItem> m_items;
	std::vector<size_t> m_visibleIndexes;
	UINT m_selectedCommandId{ 0 };

	BEGIN_MSG_MAP(CCommandPaletteDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		COMMAND_HANDLER(IDC_COMMAND_PALETTE_SEARCH, EN_CHANGE, OnSearchChanged)
		COMMAND_HANDLER(IDC_COMMAND_PALETTE_LIST, LBN_DBLCLK, OnListDoubleClick)
		COMMAND_ID_HANDLER(IDOK, OnCloseCmd)
		COMMAND_ID_HANDLER(IDCANCEL, OnCloseCmd)
	END_MSG_MAP()

	static std::wstring ToLower(std::wstring value)
	{
		::CharLowerBuffW(value.data(), static_cast<DWORD>(value.size()));
		return value;
	}

	LRESULT OnInitDialog(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/)
	{
		SetWindowTextW(WSTR(IDS_COMMAND_PALETTE_TITLE).c_str());
		SetDlgItemTextW(IDC_COMMAND_PALETTE_STATUS, WSTR(IDS_COMMAND_PALETTE_CUE).c_str());
		SetDlgItemTextW(IDCANCEL, WSTR(IDS_CANCEL).c_str());
		::SendDlgItemMessageW(m_hWnd, IDC_COMMAND_PALETTE_SEARCH, EM_SETCUEBANNER, 0, reinterpret_cast<LPARAM>(WSTR(IDS_COMMAND_PALETTE_CUE).c_str()));
		RefreshList();
		CenterWindow(GetParent());
		return TRUE;
	}

	void RefreshList()
	{
		const int searchLength = GetDlgItem(IDC_COMMAND_PALETTE_SEARCH).GetWindowTextLength();
		std::wstring search(static_cast<size_t>(searchLength) + 1, L'\0');
		GetDlgItemTextW(IDC_COMMAND_PALETTE_SEARCH, search.data(), static_cast<int>(search.size()));
		if (!search.empty() && search.back() == L'\0')
		{
			search.pop_back();
		}
		search = ToLower(search);

		CListBox list(GetDlgItem(IDC_COMMAND_PALETTE_LIST));
		list.ResetContent();
		m_visibleIndexes.clear();
		for (size_t i = 0; i < m_items.size(); ++i)
		{
			const std::wstring haystack = ToLower(m_items[i].m_caption + L" " + m_items[i].m_keywords);
			if (!search.empty() && haystack.find(search) == std::wstring::npos)
			{
				continue;
			}
			const int row = list.AddString(m_items[i].m_caption.c_str());
			if (row >= 0)
			{
				list.SetItemData(row, static_cast<DWORD_PTR>(i));
				m_visibleIndexes.push_back(i);
			}
		}
		if (list.GetCount() > 0)
		{
			list.SetCurSel(0);
			SetDlgItemTextW(IDC_COMMAND_PALETTE_STATUS, WSTR(IDS_COMMAND_PALETTE_CUE).c_str());
		}
		else
		{
			SetDlgItemTextW(IDC_COMMAND_PALETTE_STATUS, WSTR(IDS_COMMAND_PALETTE_NO_RESULTS).c_str());
		}
	}

	bool CommitSelection()
	{
		CListBox list(GetDlgItem(IDC_COMMAND_PALETTE_LIST));
		const int selection = list.GetCurSel();
		if (selection == LB_ERR)
		{
			return false;
		}
		const DWORD_PTR itemIndex = list.GetItemData(selection);
		if (itemIndex >= m_items.size())
		{
			return false;
		}
		m_selectedCommandId = m_items[static_cast<size_t>(itemIndex)].m_commandId;
		return m_selectedCommandId != 0;
	}

	LRESULT OnSearchChanged(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		RefreshList();
		return 0;
	}

	LRESULT OnListDoubleClick(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		if (CommitSelection())
		{
			EndDialog(IDOK);
		}
		return 0;
	}

	LRESULT OnCloseCmd(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		if (wID == IDOK && !CommitSelection())
		{
			return 0;
		}
		EndDialog(wID);
		return 0;
	}
};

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
	};

	// One snapshot per typing burst. Keep at most one large document in
	// addition to the history budget, rather than a copy on each keystroke.
	static constexpr size_t kUndoByteBudget = 8 * 1024 * 1024;
	static constexpr size_t kUndoEntryLimit = 100;
	static constexpr UINT_PTR kUndoTimer = 0xE930;
	static constexpr UINT kTypingPauseMs = 500;
	std::list<UndoBuffer> m_listUndo;
	size_t m_undoBytes{};
	bool m_typing{};

	void FinishTyping()
	{
		if (!m_typing)
		{
			return;
		}
		::KillTimer(m_hWnd, kUndoTimer);
		m_typing = false;
		m_currentBuffer.m_strText = GetText();
		m_view.GetSel(m_currentBuffer.m_nStartChar, m_currentBuffer.m_nEndChar);
		m_view.SetModify(m_currentBuffer.m_strText != m_text);
		UpdateStatusBar(false);
	}


	CLockNoteView m_view;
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
	std::wstring m_documentPath;
	std::string m_documentSnapshot;
	bool m_passwordChanged{ false };
	bool m_kdfChanged{ false };

	DWORD m_dwSearchFlags = FR_DOWN;
	std::string m_strSearchString;
	CFindReplaceDialog* m_pCurrentFindReplaceDialog{ nullptr };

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
	bool m_isStatusBarVisible{ true };
	bool m_isWordWrapEnabled{ true };
	bool m_isFormattingEnabled{ false };
	int m_editorBaseMarginPx{ 20 };
	static constexpr int kStatusBarParts = 2;
	bool m_showEditorHint{ false };
	bool m_titleModified{ false };
	std::wstring m_editorHint;
	std::wstring m_statsFormat;
	static constexpr int kEditorBottomOverflowEpsilonPx = 1;
	static constexpr int kTopMenuOverflowMarker = -1;
	static constexpr UINT kTopMenuOverflowCommandBase = 0xE900;
	static constexpr UINT kMenuCmdFindPreviousPlaceholder = 0xE910;
	static constexpr UINT kMenuCmdReplacePlaceholder = 0xE911;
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
	static constexpr UINT_PTR kTopBarAnimationTimerId = 0xE92B;
	static constexpr UINT kTopBarAnimationIntervalMs = 16;
	static constexpr UINT kTopBarAnimationDurationMs = 144;
	static constexpr UINT_PTR kFindPanelAnimationTimerId = 0xE92D;
	static constexpr UINT kFindPanelAnimationIntervalMs = 16;
	static constexpr UINT kFindPanelAnimationDurationMs = 120;
	static constexpr size_t kFindPanelAnimatedButtonCount = 9;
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
	COLORREF m_toolbarBackgroundColor{ RGB(32, 32, 32) };
	COLORREF m_toolbarHoverColor{ RGB(57, 57, 57) };
	COLORREF m_toolbarPressedColor{ RGB(72, 72, 72) };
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
	WNDPROC m_findDialogOriginalProc{ nullptr };
	int m_nTopBarHeight{ 50 };
	int m_nTopTitleBarHeight{ 50 };
	int m_nTopMenuHeight{ 50 };
	int m_nToolbarHeight{ 0 };
	std::vector<int> m_topMenuPopupPositions;
	std::vector<RECT> m_topMenuButtonRects;
	std::vector<std::wstring> m_topMenuCaptions;
	std::vector<int> m_topMenuOverflowPopupPositions;
	std::vector<std::wstring> m_topMenuOverflowCaptions;
	std::vector<UINT> m_toolbarCommandIds;
	std::vector<RECT> m_toolbarButtonRects;
	std::vector<std::wstring> m_toolbarButtonCaptions;
	RECT m_topBarIconRect{};
	RECT m_topBarTitleRect{};
	std::array<RECT, kTitleBarButtonCount> m_titleBarButtonRects{};
	std::wstring m_topBarTitleText;
	int m_titleBarHoveredButtonIndex{ -1 };
	int m_titleBarPressedButtonIndex{ -1 };
	int m_topMenuHoveredIndex{ -1 };
	int m_topMenuPressedIndex{ -1 };
	int m_toolbarHoveredIndex{ -1 };
	int m_toolbarPressedIndex{ -1 };
	BYTE m_topMenuHoverBlend{ 0 };
	BYTE m_titleBarHoverBlend{ 0 };
	bool m_topBarAnimationTimerActive{ false };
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
	HWND m_hPressedFindPanelButton{ nullptr };
	bool m_findPanelAnimationTimerActive{ false };
	std::array<BYTE, kFindPanelAnimatedButtonCount> m_findPanelButtonHoverBlends{};
	std::array<BYTE, kFindPanelAnimatedButtonCount> m_findPanelButtonPressBlends{};
	RECT m_findPanelRect{};
	RECT m_findPanelFindEditFrameRect{};
	RECT m_findPanelReplaceEditFrameRect{};
	RECT m_findPanelOptionsPopupRect{};
	size_t m_findPanelMatchIndex{ 0 };
	size_t m_findPanelMatchCount{ 0 };

	CMainFrame()
	{
	}

	virtual ~CMainFrame() = default;

	virtual BOOL PreTranslateMessage(MSG* pMsg)
	{
		if (!pMsg)
		{
			return FALSE;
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
			if (hFocus == m_hFindPanelFindEdit && pMsg->wParam == VK_RETURN)
			{
				m_dwSearchFlags |= FR_DOWN;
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

		if (m_pCurrentFindReplaceDialog)
		{
			if (m_pCurrentFindReplaceDialog->IsDialogMessage(pMsg))
			{
				return TRUE;
			}
		}

		const bool isEditorMessageTarget =
			m_view.m_hWnd != nullptr &&
			(pMsg->hwnd == m_view.m_hWnd || pMsg->hwnd == m_hWndClient);
		if (/*pMsg->message == WM_KEYDOWN || */pMsg->message == WM_KEYUP)
		{
			if (isEditorMessageTarget && pMsg->wParam >= VK_PRIOR && pMsg->wParam <= VK_DOWN)
			{
				UpdateStatusBar();
			}
		}
		else if (pMsg->message == WM_LBUTTONUP || pMsg->message == WM_LBUTTONDBLCLK)
		{
			if (isEditorMessageTarget && !m_isMenuPopupTracking)
			{
				UpdateStatusBar();
			}
		}

		if (CFrameWindowImpl<CMainFrame>::PreTranslateMessage(pMsg))
		{
			return TRUE;
		}

		return m_view.PreTranslateMessage(pMsg);
	}

	virtual BOOL OnIdle()
	{
		return FALSE;
	}

	BEGIN_MSG_MAP(CMainFrame)
		MESSAGE_HANDLER(WM_CREATE, OnCreate)
		MESSAGE_HANDLER(WM_ACTIVATE, OnActivate)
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
		MESSAGE_HANDLER(WM_ENTERMENULOOP, OnEnterMenuLoop)
		MESSAGE_HANDLER(WM_EXITMENULOOP, OnExitMenuLoop)
		MESSAGE_HANDLER(WM_MENUSELECT, OnMenuSelect)
		MESSAGE_HANDLER(WM_DROPFILES, OnDropFiles)
		MESSAGE_HANDLER(UWM_FINDMSGSTRING, OnFindMsgString)
		COMMAND_ID_HANDLER(ID_APP_EXIT, OnFileExit)
		COMMAND_ID_HANDLER(ID_FILE_OPEN, OnFileOpen)
		COMMAND_ID_HANDLER(ID_FILE_SAVE, OnFileSave)
		COMMAND_ID_HANDLER(ID_FILE_CHANGEPASSWORD, OnFileChangePassword)
		COMMAND_ID_HANDLER(ID_FILE_SAVE_AS, OnFileSaveAs)
		COMMAND_ID_HANDLER(ID_APP_ABOUT, OnAppAbout)
		COMMAND_ID_HANDLER(ID_EDIT_SELECT_ALL, OnEditSelectAll)
		COMMAND_ID_HANDLER(ID_EDIT_COPY, OnEditCopy)
		COMMAND_ID_HANDLER(ID_EDIT_CUT, OnEditCut)
		COMMAND_ID_HANDLER(ID_EDIT_PASTE, OnEditPaste)
		COMMAND_ID_HANDLER(ID_EDIT_UNDO, OnEditUndo)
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
		COMMAND_ID_HANDLER(ID_STEGANOS_PASSWORD_MANAGER, OnSetEncryptionMode)
		COMMAND_ID_HANDLER(ID_STEGANOS_SAFE, OnSetEncryptionMode)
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

	std::string GetText()
	{
		const int length = m_view.GetWindowTextLength();
		std::wstring wideText(static_cast<size_t>(length) + 1, L'\0');
		if (length > 0)
		{
			::GetWindowTextW(m_view, wideText.data(), length + 1);
		}
		if (!wideText.empty() && wideText.back() == L'\0')
		{
			wideText.pop_back();
		}
		return wstring_to_utf8(wideText);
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

	bool IsStatusBarVisible() const
	{
		return m_isStatusBarVisible;
	}

	void SetStatusBarVisible(const bool visible)
	{
		if (m_isStatusBarVisible == visible)
		{
			return;
		}
		m_isStatusBarVisible = visible;
		m_bTraitsChanged = true;
		LayoutMainControls();
		UpdateStatusBar();
		if (m_hWndStatusBar)
		{
			::InvalidateRect(m_hWndStatusBar, nullptr, FALSE);
		}
		Invalidate(FALSE);
	}

	bool IsWordWrapEnabled() const
	{
		return m_isWordWrapEnabled;
	}

	void SetWordWrapEnabled(const bool enabled)
	{
		if (!m_view.m_hWnd)
		{
			m_isWordWrapEnabled = enabled;
			return;
		}

		const LONG_PTR oldStyle = ::GetWindowLongPtrW(m_view, GWL_STYLE);
		LONG_PTR newStyle = oldStyle;
		newStyle |= ES_AUTOVSCROLL;
		newStyle &= ~WS_VSCROLL;
		if (enabled)
		{
			newStyle &= ~WS_HSCROLL;
			newStyle &= ~ES_AUTOHSCROLL;
		}
		else
		{
			newStyle |= WS_HSCROLL;
			newStyle |= ES_AUTOHSCROLL;
		}

		if (newStyle != oldStyle)
		{
			::SetWindowLongPtrW(m_view, GWL_STYLE, newStyle);
			::SetWindowPos(
				m_view,
				nullptr,
				0,
				0,
				0,
				0,
				SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
			m_bTraitsChanged = true;
		}
		m_isWordWrapEnabled = enabled;
		UpdateEditorVerticalScrollbarVisibility();
		UpdateStatusBar();
		m_view.Invalidate();
	}

	bool TryGetEditorLineTopY(const int lineNumber, int& yTop) const
	{
		if (!m_view.m_hWnd || !::IsWindow(m_view.m_hWnd) || lineNumber < 0)
		{
			return false;
		}

		const LRESULT charIndex = ::SendMessageW(m_view.m_hWnd, EM_LINEINDEX, static_cast<WPARAM>(lineNumber), 0);
		if (charIndex < 0)
		{
			return false;
		}

		const LRESULT packedPoint = ::SendMessageW(m_view.m_hWnd, EM_POSFROMCHAR, static_cast<WPARAM>(charIndex), 0);
		if (packedPoint == -1)
		{
			return false;
		}

		yTop = GET_Y_LPARAM(static_cast<LPARAM>(packedPoint));
		return true;
	}

	int GetEditorLinePitchPx() const
	{
		int linePitch = 0;

		int yLine0 = 0;
		int yLine1 = 0;
		if (TryGetEditorLineTopY(0, yLine0) && TryGetEditorLineTopY(1, yLine1))
		{
			linePitch = yLine1 - yLine0;
		}

		if (linePitch <= 0 && m_view.m_hWnd && ::IsWindow(m_view.m_hWnd))
		{
			HDC hdc = ::GetDC(m_view.m_hWnd);
			if (hdc != nullptr)
			{
				const HFONT hEditFont = reinterpret_cast<HFONT>(::SendMessageW(m_view.m_hWnd, WM_GETFONT, 0, 0));
				HGDIOBJ hOldObject = nullptr;
				if (hEditFont != nullptr)
				{
					hOldObject = ::SelectObject(hdc, hEditFont);
				}

				TEXTMETRICW tm{};
				if (::GetTextMetricsW(hdc, &tm))
				{
					linePitch = tm.tmHeight + tm.tmExternalLeading;
				}

				if (hOldObject != nullptr)
				{
					::SelectObject(hdc, hOldObject);
				}
				::ReleaseDC(m_view.m_hWnd, hdc);
			}
		}

		return (std::max)(1, linePitch);
	}

	bool ShouldShowEditorVerticalScrollbar() const
	{
		if (!m_view.m_hWnd || !::IsWindow(m_view.m_hWnd))
		{
			return false;
		}

		RECT textRect{};
		::SendMessageW(m_view.m_hWnd, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&textRect));
		const int textBottom = static_cast<int>(textRect.bottom);
		if (textBottom <= textRect.top)
		{
			return false;
		}

		const int lineCount = static_cast<int>(::SendMessageW(m_view.m_hWnd, EM_GETLINECOUNT, 0, 0));
		if (lineCount <= 0)
		{
			return false;
		}

		// The last character can be off-screen or on a trailing empty line.
		// Compare heights independently of the current scroll position.
		const int linePitch = GetEditorLinePitchPx();
		const int available = textBottom - textRect.top + kEditorBottomOverflowEpsilonPx;
		return lineCount > available / linePitch;
	}

	void UpdateEditorVerticalScrollbarVisibility(bool geometryChanged = true) const
	{
		if (!m_view.m_hWnd || !::IsWindow(m_view.m_hWnd))
		{
			return;
		}

		if (geometryChanged)
		{
			UpdateEditorFormattingRect();
		}
		const bool shouldShowScrollbar = ShouldShowEditorVerticalScrollbar();
		const LONG_PTR oldStyle = ::GetWindowLongPtrW(m_view.m_hWnd, GWL_STYLE);
		LONG_PTR newStyle = oldStyle;
		if (shouldShowScrollbar)
		{
			newStyle |= (WS_VSCROLL | ES_AUTOVSCROLL);
		}
		else
		{
			newStyle &= ~WS_VSCROLL;
		}

		if (newStyle != oldStyle)
		{
			::SetWindowLongPtrW(m_view.m_hWnd, GWL_STYLE, newStyle);
			::SetWindowPos(
				m_view.m_hWnd,
				nullptr,
				0,
				0,
				0,
				0,
				SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
			UpdateEditorFormattingRect();
			::ShowScrollBar(m_view.m_hWnd, SB_VERT, shouldShowScrollbar ? TRUE : FALSE);
		}
	}

	void UpdateEditorFormattingRect() const
	{
		if (!m_view.m_hWnd || !::IsWindow(m_view.m_hWnd))
		{
			return;
		}

		const LONG_PTR style = ::GetWindowLongPtrW(m_view.m_hWnd, GWL_STYLE);
		const bool isVerticalScrollbarVisible = (style & WS_VSCROLL) != 0;
		const int leftMargin = (std::max)(0, m_editorBaseMarginPx);
		int rightMargin = leftMargin;
		if (!isVerticalScrollbarVisible)
		{
			const UINT dpi = GetWindowDpiValue(m_view.m_hWnd);
			rightMargin += GetSystemMetricForDpi(SM_CXVSCROLL, dpi);
		}
		rightMargin = (std::max)(leftMargin, rightMargin);
		::SendMessageW(
			m_view.m_hWnd,
			EM_SETMARGINS,
			EC_LEFTMARGIN | EC_RIGHTMARGIN,
			MAKELPARAM(leftMargin, rightMargin));

		// Keep native edit formatting area bound to full client size.
		// Custom EM_SETRECT widths can leave a stale internal wrap boundary
		// after window resize and look like an "inner text resize zone".
		::SendMessageW(m_view.m_hWnd, EM_SETRECTNP, 0, 0);
	}

	bool IsFormattingEnabled() const
	{
		return m_isFormattingEnabled;
	}

	void SetFormattingEnabled(const bool enabled)
	{
		m_isFormattingEnabled = enabled;
	}

	void ApplyThemeSetting(const ThemeMode mode)
	{
		const UINT commandId = mode == ThemeMode::Dark
			? ID_THEME_DARK
			: (mode == ThemeMode::Light ? ID_THEME_LIGHT : ID_THEME_SYSTEM);
		BOOL bHandled = FALSE;
		OnChangeTheme(0, static_cast<WORD>(commandId), nullptr, bHandled);
	}

	void ApplyFontFaceByName(const std::string& fontName)
	{
		UINT commandId = ID_FONT_CONSOLAS;
		if (fontName == NAME_FONT_ARIAL)
		{
			commandId = ID_FONT_ARIAL;
		}
		else if (fontName == NAME_FONT_COURIER_NEW)
		{
			commandId = ID_FONT_COURIER_NEW;
		}
		else if (fontName == NAME_FONT_LUCIDA_CONSOLE)
		{
			commandId = ID_FONT_LUCIDA_CONSOLE;
		}
		else if (fontName == NAME_FONT_TAHOMA)
		{
			commandId = ID_FONT_TAHOMA;
		}
		else if (fontName == NAME_FONT_VERDANA)
		{
			commandId = ID_FONT_VERDANA;
		}
		else if (fontName == NAME_FONT_CASCADIA_CODE)
		{
			commandId = ID_FONT_CASCADIA_CODE;
		}

		BOOL bHandled = FALSE;
		OnViewFontTypeFace(0, static_cast<WORD>(commandId), nullptr, bHandled);
	}

	void ApplyFontSizeValue(const int fontSize)
	{
		UINT commandId = ID_VIEW_FONTSIZE_10;
		switch (fontSize)
		{
		case 9:
			commandId = ID_VIEW_FONTSIZE_9;
			break;
		case 12:
			commandId = ID_VIEW_FONTSIZE_12;
			break;
		case 14:
			commandId = ID_VIEW_FONTSIZE_14;
			break;
		case 10:
		default:
			commandId = ID_VIEW_FONTSIZE_10;
			break;
		}

		BOOL bHandled = FALSE;
		OnViewFontSize(0, static_cast<WORD>(commandId), nullptr, bHandled);
	}

	void ApplyLanguageById(const WORD langId)
	{
		BOOL bHandled = FALSE;
		OnChangeLanguage(0, langId, nullptr, bHandled);
	}

	std::wstring GetLanguageDisplayName() const
	{
		switch (static_cast<WORD>(m_nLanguage))
		{
		case LANG_RUSSIAN:
			return L"\u0420\u0443\u0441\u0441\u043a\u0438\u0439";
		case LANG_GERMAN:
			return L"Deutsch";
		case LANG_FRENCH:
			return L"Fran\u00E7ais";
		case LANG_SPANISH:
			return L"Espa\u00F1ol";
		case LANG_ITALIAN:
			return L"Italiano";
		case LANG_PORTUGUESE:
			return L"Portugu\u00EAs";
		case LANG_DUTCH:
			return L"Nederlands";
		case LANG_SWEDISH:
			return L"Svenska";
		case LANG_POLISH:
			return L"Polski";
		case LANG_ENGLISH:
		default:
			return L"English";
		}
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
			const COLORREF borderColor = BlendColors(captionColor, m_topBarTextColor, m_isDarkThemeApplied ? 22 : 14);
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

	void ApplyExplorerTheme(HWND hWndTarget, const bool dark) const
	{
		using SetWindowThemeFn = HRESULT(WINAPI*)(HWND, LPCWSTR, LPCWSTR);
		if (hWndTarget == nullptr)
		{
			return;
		}

		HMODULE hUxTheme = ::LoadLibraryW(L"uxtheme.dll");
		if (!hUxTheme)
		{
			return;
		}

		const auto setWindowTheme = reinterpret_cast<SetWindowThemeFn>(::GetProcAddress(hUxTheme, "SetWindowTheme"));
		if (setWindowTheme)
		{
			setWindowTheme(hWndTarget, dark ? L"DarkMode_Explorer" : L"Explorer", nullptr);
		}

		::FreeLibrary(hUxTheme);
	}

	void ApplyWindowThemeName(HWND hWndTarget, LPCWSTR themeName) const
	{
		using SetWindowThemeFn = HRESULT(WINAPI*)(HWND, LPCWSTR, LPCWSTR);
		if (hWndTarget == nullptr)
		{
			return;
		}

		HMODULE hUxTheme = ::LoadLibraryW(L"uxtheme.dll");
		if (!hUxTheme)
		{
			return;
		}

		const auto setWindowTheme = reinterpret_cast<SetWindowThemeFn>(::GetProcAddress(hUxTheme, "SetWindowTheme"));
		if (setWindowTheme)
		{
			setWindowTheme(hWndTarget, themeName, nullptr);
		}

		::FreeLibrary(hUxTheme);
	}

	void ApplyEditorViewTheme() const
	{
		if (m_view.m_hWnd == nullptr)
		{
			return;
		}

		// Keep scrollbar visuals on the modern Explorer metrics regardless of theme mode.
		// Dark foreground/background colors are applied separately through paint/theme logic.
		ApplyWindowThemeName(m_view.m_hWnd, L"Explorer");
		ApplyDarkModeForWindow(m_view.m_hWnd);
	}

	void ApplyStatusBarTheme() const
	{
		using SetWindowThemeFn = HRESULT(WINAPI*)(HWND, LPCWSTR, LPCWSTR);
		if (m_hWndStatusBar == nullptr)
		{
			return;
		}

		HMODULE hUxTheme = ::LoadLibraryW(L"uxtheme.dll");
		if (!hUxTheme)
		{
			return;
		}

		const auto setWindowTheme = reinterpret_cast<SetWindowThemeFn>(::GetProcAddress(hUxTheme, "SetWindowTheme"));
		if (setWindowTheme)
		{
			// Status bar is fully owner-drawn; disable themed borders/separators.
			setWindowTheme(m_hWndStatusBar, L"", L"");
		}

		::FreeLibrary(hUxTheme);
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

	static LPCWSTR GetFindDialogOwnerPropName()
	{
		return L"LockNote2.FindDialogOwner";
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
			const LRESULT result = ::CallWindowProcW(originalProc, hWnd, uMsg, wParam, lParam);
			if ((uMsg == WM_PAINT || uMsg == WM_PRINTCLIENT) && self && hWnd == self->m_view.m_hWnd &&
				self->m_showEditorHint && ::GetWindowTextLengthW(hWnd) == 0)
			{
				HDC dc = wParam ? reinterpret_cast<HDC>(wParam) : ::GetDC(hWnd);
				if (dc)
				{
					self->DrawEditorHint(dc);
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

	void AttachFindDialogSubclass(HWND hFindDlg)
	{
		if (hFindDlg == nullptr || !::IsWindow(hFindDlg))
		{
			return;
		}

		const auto currentProc = reinterpret_cast<WNDPROC>(::GetWindowLongPtrW(hFindDlg, GWLP_WNDPROC));
		const auto findDialogProc = static_cast<WNDPROC>(&CMainFrame::FindDialogWindowProc);
		if (currentProc == findDialogProc && m_findDialogOriginalProc != nullptr)
		{
			::SetPropW(hFindDlg, GetFindDialogOwnerPropName(), reinterpret_cast<HANDLE>(this));
			return;
		}

		m_findDialogOriginalProc = currentProc;
		::SetPropW(hFindDlg, GetFindDialogOwnerPropName(), reinterpret_cast<HANDLE>(this));
		::SetWindowLongPtrW(hFindDlg, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(findDialogProc));
	}

	void DetachFindDialogSubclass(HWND hFindDlg)
	{
		if (hFindDlg == nullptr || !::IsWindow(hFindDlg))
		{
			return;
		}

		const auto findDialogProc = static_cast<WNDPROC>(&CMainFrame::FindDialogWindowProc);
		const auto currentProc = reinterpret_cast<WNDPROC>(::GetWindowLongPtrW(hFindDlg, GWLP_WNDPROC));
		if (currentProc == findDialogProc && m_findDialogOriginalProc != nullptr)
		{
			::SetWindowLongPtrW(hFindDlg, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(m_findDialogOriginalProc));
		}

		::RemovePropW(hFindDlg, GetFindDialogOwnerPropName());
		m_findDialogOriginalProc = nullptr;
	}

	static LRESULT CALLBACK FindDialogWindowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
	{
		auto* self = reinterpret_cast<CMainFrame*>(::GetPropW(hWnd, GetFindDialogOwnerPropName()));
		WNDPROC originalProc = (self != nullptr) ? self->m_findDialogOriginalProc : nullptr;
		if (uMsg == WM_PAINT && originalProc != nullptr)
		{
			const LRESULT result = ::CallWindowProcW(originalProc, hWnd, uMsg, wParam, lParam);
			if (self != nullptr)
			{
				self->DrawFindDialogGroupBoxOverlay(hWnd);
			}
			return result;
		}
		if ((uMsg == WM_SIZE || uMsg == WM_WINDOWPOSCHANGED) && originalProc != nullptr)
		{
			const LRESULT result = ::CallWindowProcW(originalProc, hWnd, uMsg, wParam, lParam);
			if (self != nullptr && self->m_isDarkThemeApplied)
			{
				self->DrawFindDialogGroupBoxOverlay(hWnd);
			}
			return result;
		}

		if (self != nullptr && self->m_isDarkThemeApplied)
		{
			switch (uMsg)
			{
			case WM_COMMAND:
				break;
			case WM_DRAWITEM:
			{
				const auto* pDrawItem = reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
				if (self->DrawFindDialogButton(pDrawItem))
				{
					return TRUE;
				}
				break;
			}
			case WM_ERASEBKGND:
			{
				if (self->m_frameBackgroundBrush.m_hBrush)
				{
					RECT rcClient{};
					::GetClientRect(hWnd, &rcClient);
					::FillRect(reinterpret_cast<HDC>(wParam), &rcClient, self->m_frameBackgroundBrush.m_hBrush);
					return TRUE;
				}
				break;
			}
			case WM_CTLCOLORDLG:
			case WM_CTLCOLORSTATIC:
			{
				if (self->m_frameBackgroundBrush.m_hBrush)
				{
					HDC hdc = reinterpret_cast<HDC>(wParam);
					::SetBkMode(hdc, TRANSPARENT);
					::SetBkColor(hdc, self->m_frameBackgroundColor);
					::SetTextColor(hdc, self->m_topBarTextColor);
					return reinterpret_cast<LRESULT>(self->m_frameBackgroundBrush.m_hBrush);
				}
				break;
			}
			case WM_CTLCOLORBTN:
			{
				if (self->m_frameBackgroundBrush.m_hBrush)
				{
					HDC hdc = reinterpret_cast<HDC>(wParam);
					HWND hControl = reinterpret_cast<HWND>(lParam);
					const LONG_PTR style = (hControl != nullptr) ? ::GetWindowLongPtrW(hControl, GWL_STYLE) : 0;
					const LONG_PTR buttonType = style & BS_TYPEMASK;
					const bool isRadioOrCheck =
						buttonType == BS_AUTORADIOBUTTON ||
						buttonType == BS_RADIOBUTTON ||
						buttonType == BS_AUTO3STATE ||
						buttonType == BS_3STATE ||
						buttonType == BS_AUTOCHECKBOX ||
						buttonType == BS_CHECKBOX ||
						buttonType == BS_GROUPBOX;
					if (isRadioOrCheck)
					{
						::SetBkMode(hdc, TRANSPARENT);
						::SetBkColor(hdc, self->m_frameBackgroundColor);
						::SetTextColor(hdc, self->m_topBarTextColor);
						return reinterpret_cast<LRESULT>(self->m_frameBackgroundBrush.m_hBrush);
					}
				}
				break;
			}
			case WM_CTLCOLOREDIT:
			{
				HDC hdc = reinterpret_cast<HDC>(wParam);
				::SetBkMode(hdc, OPAQUE);
				::SetBkColor(hdc, self->m_viewBackgroundColor);
				::SetTextColor(hdc, self->m_viewTextColor);
				if (self->m_viewBackgroundBrush.m_hBrush)
				{
					return reinterpret_cast<LRESULT>(self->m_viewBackgroundBrush.m_hBrush);
				}
				if (self->m_frameBackgroundBrush.m_hBrush)
				{
					return reinterpret_cast<LRESULT>(self->m_frameBackgroundBrush.m_hBrush);
				}
				break;
			}
			default:
				break;
			}
		}

		if (uMsg == WM_NCDESTROY && self != nullptr)
		{
			::RemovePropW(hWnd, GetFindDialogOwnerPropName());
			self->m_findDialogOriginalProc = nullptr;
		}

		if (originalProc != nullptr)
		{
			return ::CallWindowProcW(originalProc, hWnd, uMsg, wParam, lParam);
		}
		return ::DefWindowProcW(hWnd, uMsg, wParam, lParam);
	}

	static HWND FindFirstGroupBoxControl(HWND hParent)
	{
		if (hParent == nullptr)
		{
			return nullptr;
		}

		HWND hChild = nullptr;
		while ((hChild = ::FindWindowExW(hParent, hChild, L"Button", nullptr)) != nullptr)
		{
			const LONG_PTR style = ::GetWindowLongPtrW(hChild, GWL_STYLE);
			if ((style & BS_TYPEMASK) == BS_GROUPBOX)
			{
				return hChild;
			}
		}
		return nullptr;
	}

	static bool IsFindDialogPushButtonType(const LONG_PTR buttonType)
	{
		return
			buttonType == BS_PUSHBUTTON ||
			buttonType == BS_DEFPUSHBUTTON ||
			buttonType == BS_OWNERDRAW;
	}

	static bool IsFindDialogCheckboxControlId(const int controlId)
	{
		return controlId == chx1 || controlId == chx2;
	}

	static bool IsFindDialogDirectionRadioControlId(const int controlId)
	{
		return controlId == rad1 || controlId == rad2;
	}

	static bool IsFindDialogToggleControlId(const int controlId)
	{
		return IsFindDialogCheckboxControlId(controlId) || IsFindDialogDirectionRadioControlId(controlId);
	}

	void NormalizeFindDialogEditStyles(HWND hEdit) const
	{
		if (!m_isDarkThemeApplied || hEdit == nullptr || !::IsWindow(hEdit))
		{
			return;
		}

		bool changed = false;
		const LONG_PTR exStyle = ::GetWindowLongPtrW(hEdit, GWL_EXSTYLE);
		const LONG_PTR desiredExStyle = exStyle & ~WS_EX_CLIENTEDGE & ~WS_EX_STATICEDGE & ~WS_EX_WINDOWEDGE;
		if (desiredExStyle != exStyle)
		{
			::SetWindowLongPtrW(hEdit, GWL_EXSTYLE, desiredExStyle);
			changed = true;
		}

		const LONG_PTR style = ::GetWindowLongPtrW(hEdit, GWL_STYLE);
		const LONG_PTR desiredStyle = style | WS_BORDER;
		if (desiredStyle != style)
		{
			::SetWindowLongPtrW(hEdit, GWL_STYLE, desiredStyle);
			changed = true;
		}

		if (changed)
		{
			::SetWindowPos(
				hEdit,
				nullptr,
				0,
				0,
				0,
				0,
				SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
		}
	}

	void UpdateFindDialogButtonStyles(HWND hButton) const
	{
		if (hButton == nullptr || !::IsWindow(hButton))
		{
			return;
		}

		const int controlId = ::GetDlgCtrlID(hButton);
		const LONG_PTR style = ::GetWindowLongPtrW(hButton, GWL_STYLE);
		const LONG_PTR buttonType = style & BS_TYPEMASK;
		const bool isToggleControl = IsFindDialogToggleControlId(controlId);
		const bool useOwnerDraw = m_isDarkThemeApplied &&
			(controlId == IDOK || controlId == IDCANCEL || (IsFindDialogPushButtonType(buttonType) && !isToggleControl));

		LONG_PTR desiredStyle = style;
		if (useOwnerDraw)
		{
			desiredStyle = (style & ~BS_TYPEMASK) | BS_OWNERDRAW;
		}
		else if (buttonType == BS_OWNERDRAW)
		{
			LONG_PTR restoreButtonType = BS_PUSHBUTTON;
			if (controlId == IDOK)
			{
				restoreButtonType = BS_DEFPUSHBUTTON;
			}
			else if (IsFindDialogDirectionRadioControlId(controlId))
			{
				restoreButtonType = BS_AUTORADIOBUTTON;
			}
			else if (IsFindDialogCheckboxControlId(controlId))
			{
				restoreButtonType = BS_AUTOCHECKBOX;
			}
			desiredStyle = (style & ~BS_TYPEMASK) | restoreButtonType;
		}

		if (desiredStyle != style)
		{
			::SetWindowLongPtrW(hButton, GWL_STYLE, desiredStyle);
			::SetWindowPos(
				hButton,
				nullptr,
				0,
				0,
				0,
				0,
				SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
		}
	}

	bool DrawFindDialogToggleButton(const DRAWITEMSTRUCT* pDrawItem, const HWND hButton) const
	{
		if (pDrawItem == nullptr || hButton == nullptr || !::IsWindow(hButton))
		{
			return false;
		}

		const int controlId = ::GetDlgCtrlID(hButton);
		const bool isCheckbox = IsFindDialogCheckboxControlId(controlId);
		const bool isDirectionRadio = IsFindDialogDirectionRadioControlId(controlId);
		if (!isCheckbox && !isDirectionRadio)
		{
			return false;
		}

		HDC hdc = pDrawItem->hDC;
		const RECT rc = pDrawItem->rcItem;
		const bool isDisabled = (pDrawItem->itemState & ODS_DISABLED) != 0;
		const bool hasFocus = (pDrawItem->itemState & ODS_FOCUS) != 0;
		const bool isChecked = (::SendMessageW(hButton, BM_GETCHECK, 0, 0) == BST_CHECKED);
		const int dpiX = GetDeviceCaps(hdc, LOGPIXELSX);

		CBrush backgroundBrush;
		backgroundBrush.CreateSolidBrush(m_frameBackgroundColor);
		::FillRect(hdc, &rc, backgroundBrush);

		const int glyphSize = MulDiv(14, dpiX, 96);
		const int leftInset = MulDiv(2, dpiX, 96);
		const int glyphTop = rc.top + ((rc.bottom - rc.top - glyphSize) / 2);
		RECT rcGlyph{
			rc.left + leftInset,
			glyphTop,
			rc.left + leftInset + glyphSize,
			glyphTop + glyphSize
		};

		const COLORREF borderColor = isDisabled ? RGB(112, 112, 112) : RGB(178, 178, 178);
		const COLORREF fillColor = RGB(35, 35, 35);
		const COLORREF accentColor = RGB(77, 166, 255);
		const COLORREF textColor = isDisabled ? RGB(128, 128, 128) : m_topBarTextColor;

		if (isCheckbox)
		{
			HBRUSH hFillBrush = ::CreateSolidBrush(fillColor);
			HPEN hBorderPen = ::CreatePen(PS_SOLID, 1, borderColor);
			HGDIOBJ hOldPen = hBorderPen ? ::SelectObject(hdc, hBorderPen) : nullptr;
			HGDIOBJ hOldBrush = hFillBrush ? ::SelectObject(hdc, hFillBrush) : nullptr;
			::Rectangle(hdc, rcGlyph.left, rcGlyph.top, rcGlyph.right, rcGlyph.bottom);
			if (hOldBrush != nullptr)
			{
				::SelectObject(hdc, hOldBrush);
			}
			if (hOldPen != nullptr)
			{
				::SelectObject(hdc, hOldPen);
			}
			if (hBorderPen != nullptr)
			{
				::DeleteObject(hBorderPen);
			}
			if (hFillBrush != nullptr)
			{
				::DeleteObject(hFillBrush);
			}

			if (isChecked)
			{
				HPEN hCheckPen = ::CreatePen(PS_SOLID, (std::max)(1, MulDiv(2, dpiX, 96)), accentColor);
				HGDIOBJ hOldCheckPen = hCheckPen ? ::SelectObject(hdc, hCheckPen) : nullptr;
				::MoveToEx(hdc, rcGlyph.left + MulDiv(3, dpiX, 96), rcGlyph.top + MulDiv(7, dpiX, 96), nullptr);
				::LineTo(hdc, rcGlyph.left + MulDiv(6, dpiX, 96), rcGlyph.bottom - MulDiv(3, dpiX, 96));
				::LineTo(hdc, rcGlyph.right - MulDiv(2, dpiX, 96), rcGlyph.top + MulDiv(3, dpiX, 96));
				if (hOldCheckPen != nullptr)
				{
					::SelectObject(hdc, hOldCheckPen);
				}
				if (hCheckPen != nullptr)
				{
					::DeleteObject(hCheckPen);
				}
			}
		}
		else
		{
			HBRUSH hFillBrush = ::CreateSolidBrush(fillColor);
			HPEN hBorderPen = ::CreatePen(PS_SOLID, 1, borderColor);
			HGDIOBJ hOldPen = hBorderPen ? ::SelectObject(hdc, hBorderPen) : nullptr;
			HGDIOBJ hOldBrush = hFillBrush ? ::SelectObject(hdc, hFillBrush) : nullptr;
			::Ellipse(hdc, rcGlyph.left, rcGlyph.top, rcGlyph.right, rcGlyph.bottom);
			if (hOldBrush != nullptr)
			{
				::SelectObject(hdc, hOldBrush);
			}
			if (hOldPen != nullptr)
			{
				::SelectObject(hdc, hOldPen);
			}
			if (hBorderPen != nullptr)
			{
				::DeleteObject(hBorderPen);
			}
			if (hFillBrush != nullptr)
			{
				::DeleteObject(hFillBrush);
			}

			if (isChecked)
			{
				RECT rcDot = rcGlyph;
				::InflateRect(&rcDot, -MulDiv(4, dpiX, 96), -MulDiv(4, dpiX, 96));
				HBRUSH hDotBrush = ::CreateSolidBrush(accentColor);
				HGDIOBJ hOldDotPen = ::SelectObject(hdc, ::GetStockObject(NULL_PEN));
				HGDIOBJ hOldDotBrush = hDotBrush ? ::SelectObject(hdc, hDotBrush) : nullptr;
				::Ellipse(hdc, rcDot.left, rcDot.top, rcDot.right, rcDot.bottom);
				if (hOldDotBrush != nullptr)
				{
					::SelectObject(hdc, hOldDotBrush);
				}
				if (hOldDotPen != nullptr)
				{
					::SelectObject(hdc, hOldDotPen);
				}
				if (hDotBrush != nullptr)
				{
					::DeleteObject(hDotBrush);
				}
			}
		}

		wchar_t caption[160]{};
		::GetWindowTextW(hButton, caption, static_cast<int>(std::size(caption)));
		::SetBkMode(hdc, TRANSPARENT);
		::SetTextColor(hdc, textColor);
		RECT rcText = rc;
		rcText.left = rcGlyph.right + MulDiv(8, dpiX, 96);
		::DrawTextW(hdc, caption, -1, &rcText, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);

		if (hasFocus && !isDisabled)
		{
			RECT rcFocus = rcText;
			rcFocus.right = (std::max)(rcFocus.left + 1, rcFocus.right - MulDiv(2, dpiX, 96));
			::InflateRect(&rcFocus, -1, -2);
			::DrawFocusRect(hdc, &rcFocus);
		}

		return true;
	}

	bool DrawFindDialogButton(const DRAWITEMSTRUCT* pDrawItem) const
	{
		if (!m_isDarkThemeApplied || pDrawItem == nullptr || pDrawItem->CtlType != ODT_BUTTON)
		{
			return false;
		}

		const HWND hButton = pDrawItem->hwndItem;
		if (hButton == nullptr || !::IsWindow(hButton))
		{
			return false;
		}

		const LONG_PTR style = ::GetWindowLongPtrW(hButton, GWL_STYLE);
		if ((style & BS_TYPEMASK) != BS_OWNERDRAW)
		{
			return false;
		}

		if (DrawFindDialogToggleButton(pDrawItem, hButton))
		{
			return true;
		}

		HDC hdc = pDrawItem->hDC;
		RECT rc = pDrawItem->rcItem;
		const bool isDisabled = (pDrawItem->itemState & ODS_DISABLED) != 0;
		const bool isPressed = (pDrawItem->itemState & ODS_SELECTED) != 0;
		const bool isHot = (pDrawItem->itemState & ODS_HOTLIGHT) != 0;
		const bool isDefault = (pDrawItem->itemState & ODS_DEFAULT) != 0;
		const bool hasFocus = (pDrawItem->itemState & ODS_FOCUS) != 0;

		COLORREF backgroundColor = RGB(44, 44, 44);
		COLORREF borderColor = RGB(124, 124, 124);
		COLORREF textColor = m_topBarTextColor;
		if (isDisabled)
		{
			backgroundColor = RGB(50, 50, 50);
			borderColor = RGB(88, 88, 88);
			textColor = RGB(130, 130, 130);
		}
		else if (isPressed)
		{
			backgroundColor = RGB(62, 62, 62);
			borderColor = RGB(140, 140, 140);
		}
		else if (isHot)
		{
			backgroundColor = RGB(55, 55, 55);
			borderColor = RGB(150, 150, 150);
		}
		else if (isDefault)
		{
			borderColor = RGB(168, 168, 168);
		}

		CBrush backgroundBrush;
		backgroundBrush.CreateSolidBrush(backgroundColor);
		::FillRect(hdc, &rc, backgroundBrush);

		HPEN hBorderPen = ::CreatePen(PS_SOLID, 1, borderColor);
		HGDIOBJ hOldPen = hBorderPen ? ::SelectObject(hdc, hBorderPen) : nullptr;
		HGDIOBJ hOldBrush = ::SelectObject(hdc, ::GetStockObject(NULL_BRUSH));
		::Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
		if (hOldBrush != nullptr)
		{
			::SelectObject(hdc, hOldBrush);
		}
		if (hOldPen != nullptr)
		{
			::SelectObject(hdc, hOldPen);
		}
		if (hBorderPen != nullptr)
		{
			::DeleteObject(hBorderPen);
		}

		wchar_t caption[128]{};
		::GetWindowTextW(hButton, caption, static_cast<int>(std::size(caption)));
		::SetBkMode(hdc, TRANSPARENT);
		::SetTextColor(hdc, textColor);
		RECT rcText = rc;
		rcText.left += 6;
		rcText.right -= 6;
		::DrawTextW(hdc, caption, -1, &rcText, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_HIDEPREFIX | DT_END_ELLIPSIS);

		if (hasFocus && !isDisabled)
		{
			RECT rcFocus = rc;
			::InflateRect(&rcFocus, -4, -4);
			::DrawFocusRect(hdc, &rcFocus);
		}

		return true;
	}

	void SyncFindDialogGroupBoxVisibility(HWND hFindDlg) const
	{
		const HWND hGroupBox = FindFirstGroupBoxControl(hFindDlg);
		if (hGroupBox == nullptr)
		{
			return;
		}

		::ShowWindow(hGroupBox, m_isDarkThemeApplied ? SW_HIDE : SW_SHOWNA);
	}

	void DrawFindDialogGroupBoxOverlay(HWND hFindDlg) const
	{
		if (!m_isDarkThemeApplied || hFindDlg == nullptr || !::IsWindow(hFindDlg))
		{
			return;
		}

		const HWND hGroupBox = FindFirstGroupBoxControl(hFindDlg);
		if (hGroupBox == nullptr || ::IsWindowVisible(hGroupBox))
		{
			return;
		}

		RECT rcGroup{};
		::GetWindowRect(hGroupBox, &rcGroup);
		::MapWindowPoints(nullptr, hFindDlg, reinterpret_cast<LPPOINT>(&rcGroup), 2);
		if (rcGroup.right <= rcGroup.left || rcGroup.bottom <= rcGroup.top)
		{
			return;
		}

		wchar_t caption[128]{};
		::GetWindowTextW(hGroupBox, caption, static_cast<int>(std::size(caption)));
		const int captionLength = lstrlenW(caption);

		HDC hdc = ::GetDC(hFindDlg);
		if (hdc == nullptr)
		{
			return;
		}

		HFONT hOldFont = reinterpret_cast<HFONT>(::SelectObject(hdc, GetUiFontHandle()));
		::SetTextColor(hdc, m_topBarTextColor);
		::SetBkColor(hdc, m_frameBackgroundColor);
		::SetBkMode(hdc, TRANSPARENT);

		const int dpiX = GetDeviceCaps(hdc, LOGPIXELSX);
		const int titleInset = MulDiv(9, dpiX, 96);
		const int captionPadding = MulDiv(4, dpiX, 96);
		const int titleGap = MulDiv(2, dpiX, 96);
		const int minBorderTopOffset = MulDiv(6, dpiX, 96);

		SIZE captionSize{};
		if (captionLength > 0)
		{
			::GetTextExtentPoint32W(hdc, caption, captionLength, &captionSize);
		}

		const int textHeight = (std::max)(static_cast<int>(captionSize.cy), MulDiv(13, dpiX, 96));
		const int borderTop = rcGroup.top + (std::max)(textHeight / 2, minBorderTopOffset);
		const int borderLeft = rcGroup.left;
		const int borderRight = rcGroup.right - 1;
		const int borderBottom = rcGroup.bottom - 1;
		if (borderRight <= borderLeft || borderBottom <= borderTop)
		{
			if (hOldFont != nullptr)
			{
				::SelectObject(hdc, hOldFont);
			}
			::ReleaseDC(hFindDlg, hdc);
			return;
		}

		const RECT rcTitleText{
			rcGroup.left + titleInset,
			rcGroup.top,
			rcGroup.left + titleInset + static_cast<int>(captionSize.cx),
			rcGroup.top + textHeight
		};

		RECT rcTitleBackground{
			rcTitleText.left - captionPadding,
			rcTitleText.top,
			rcTitleText.right + captionPadding,
			rcTitleText.bottom
		};
		if (m_frameBackgroundBrush.m_hBrush)
		{
			::FillRect(hdc, &rcTitleBackground, m_frameBackgroundBrush.m_hBrush);
		}
		else
		{
			::SetDCBrushColor(hdc, m_frameBackgroundColor);
			::FillRect(hdc, &rcTitleBackground, static_cast<HBRUSH>(::GetStockObject(DC_BRUSH)));
		}

		HPEN hBorderPen = ::CreatePen(PS_SOLID, 1, RGB(98, 98, 98));
		HGDIOBJ hOldPen = hBorderPen ? ::SelectObject(hdc, hBorderPen) : nullptr;
		if (hOldPen != nullptr)
		{
			if (captionLength > 0)
			{
				const int topLineLeftEnd = (std::max)(borderLeft, static_cast<int>(rcTitleBackground.left) - titleGap);
				const int topLineRightStart = (std::min)(borderRight, static_cast<int>(rcTitleBackground.right) + titleGap);
				if (topLineLeftEnd > borderLeft)
				{
					::MoveToEx(hdc, borderLeft, borderTop, nullptr);
					::LineTo(hdc, topLineLeftEnd, borderTop);
				}
				if (topLineRightStart < borderRight)
				{
					::MoveToEx(hdc, topLineRightStart, borderTop, nullptr);
					::LineTo(hdc, borderRight, borderTop);
				}
			}
			else
			{
				::MoveToEx(hdc, borderLeft, borderTop, nullptr);
				::LineTo(hdc, borderRight, borderTop);
			}
			::MoveToEx(hdc, borderLeft, borderTop, nullptr);
			::LineTo(hdc, borderLeft, borderBottom);
			::MoveToEx(hdc, borderRight, borderTop, nullptr);
			::LineTo(hdc, borderRight, borderBottom);
			::MoveToEx(hdc, borderLeft, borderBottom, nullptr);
			::LineTo(hdc, borderRight, borderBottom);
		}

		if (captionLength > 0)
		{
			RECT rcCaptionDraw = rcTitleText;
			::DrawTextW(hdc, caption, captionLength, &rcCaptionDraw, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_NOPREFIX);
		}

		if (hOldPen != nullptr)
		{
			::SelectObject(hdc, hOldPen);
		}
		if (hBorderPen != nullptr)
		{
			::DeleteObject(hBorderPen);
		}
		if (hOldFont != nullptr)
		{
			::SelectObject(hdc, hOldFont);
		}
		::ReleaseDC(hFindDlg, hdc);
	}

	void CenterFindDialogToMainWindow(HWND hFindDlg) const
	{
		if (hFindDlg == nullptr || !::IsWindow(hFindDlg) || m_hWnd == nullptr || !::IsWindow(m_hWnd))
		{
			return;
		}

		RECT rcDialog{};
		RECT rcMain{};
		::GetWindowRect(hFindDlg, &rcDialog);
		::GetWindowRect(m_hWnd, &rcMain);

		const int dialogWidth = rcDialog.right - rcDialog.left;
		const int dialogHeight = rcDialog.bottom - rcDialog.top;
		if (dialogWidth <= 0 || dialogHeight <= 0)
		{
			return;
		}

		HMONITOR hMonitor = ::MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTONEAREST);
		MONITORINFO monitorInfo{ sizeof(monitorInfo) };
		if (hMonitor == nullptr || !::GetMonitorInfoW(hMonitor, &monitorInfo))
		{
			return;
		}

		const RECT rcWork = monitorInfo.rcWork;
		int x = rcMain.left + ((rcMain.right - rcMain.left) - dialogWidth) / 2;
		int y = rcMain.top + ((rcMain.bottom - rcMain.top) - dialogHeight) / 2;
		const int workLeft = static_cast<int>(rcWork.left);
		const int workTop = static_cast<int>(rcWork.top);
		const int workRight = static_cast<int>(rcWork.right);
		const int workBottom = static_cast<int>(rcWork.bottom);
		x = (std::max)(workLeft, (std::min)(x, workRight - dialogWidth));
		y = (std::max)(workTop, (std::min)(y, workBottom - dialogHeight));

		::SetWindowPos(
			hFindDlg,
			nullptr,
			x,
			y,
			0,
			0,
			SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
	}

	bool HandleFindDialogToggleClick(HWND hFindDlg, HWND hControl) const
	{
		if (!m_isDarkThemeApplied || hFindDlg == nullptr || hControl == nullptr || !::IsWindow(hControl))
		{
			return false;
		}

		const LONG_PTR style = ::GetWindowLongPtrW(hControl, GWL_STYLE);
		if ((style & BS_TYPEMASK) != BS_OWNERDRAW)
		{
			return false;
		}

		const int controlId = ::GetDlgCtrlID(hControl);
		if (IsFindDialogCheckboxControlId(controlId))
		{
			const LRESULT oldState = ::SendMessageW(hControl, BM_GETCHECK, 0, 0);
			::SendMessageW(hControl, BM_SETCHECK, (oldState == BST_CHECKED) ? BST_UNCHECKED : BST_CHECKED, 0);
			::InvalidateRect(hControl, nullptr, FALSE);
			return true;
		}

		if (IsFindDialogDirectionRadioControlId(controlId))
		{
			HWND hUp = ::GetDlgItem(hFindDlg, rad1);
			HWND hDown = ::GetDlgItem(hFindDlg, rad2);
			if (hUp != nullptr)
			{
				::SendMessageW(hUp, BM_SETCHECK, (controlId == rad1) ? BST_CHECKED : BST_UNCHECKED, 0);
				::InvalidateRect(hUp, nullptr, FALSE);
			}
			if (hDown != nullptr)
			{
				::SendMessageW(hDown, BM_SETCHECK, (controlId == rad2) ? BST_CHECKED : BST_UNCHECKED, 0);
				::InvalidateRect(hDown, nullptr, FALSE);
			}
			return true;
		}

		return false;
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

	void ApplyFindDialogTheme()
	{
		if (m_pCurrentFindReplaceDialog == nullptr || !::IsWindow(m_pCurrentFindReplaceDialog->m_hWnd))
		{
			return;
		}

		const HWND hFindDlg = m_pCurrentFindReplaceDialog->m_hWnd;
		AttachFindDialogSubclass(hFindDlg);
		ApplyDarkModeForWindow(hFindDlg);
		ApplyExplorerTheme(hFindDlg, m_isDarkThemeApplied);

		::EnumChildWindows(
			hFindDlg,
			[](HWND hWndChild, LPARAM lParam) -> BOOL
			{
				const auto* self = reinterpret_cast<const CMainFrame*>(lParam);
				if (self != nullptr)
				{
					wchar_t className[32]{};
					::GetClassNameW(hWndChild, className, static_cast<int>(std::size(className)));
					const bool isButtonClass = ::lstrcmpiW(className, L"Button") == 0;
					const bool isEditClass = ::lstrcmpiW(className, L"Edit") == 0;
					const LONG_PTR style = isButtonClass ? ::GetWindowLongPtrW(hWndChild, GWL_STYLE) : 0;
					const LONG_PTR buttonType = style & BS_TYPEMASK;
					const int controlId = ::GetDlgCtrlID(hWndChild);

					self->ApplyDarkModeForWindow(hWndChild);
					if (self->m_isDarkThemeApplied && isButtonClass && buttonType == BS_GROUPBOX)
					{
						self->ApplyWindowThemeName(hWndChild, L"");
					}
					else if (isButtonClass && (self->IsFindDialogPushButtonType(buttonType) || self->IsFindDialogToggleControlId(controlId)))
					{
						self->ApplyWindowThemeName(hWndChild, self->m_isDarkThemeApplied ? L"" : L"Explorer");
						self->UpdateFindDialogButtonStyles(hWndChild);
					}
					else if (self->m_isDarkThemeApplied && isEditClass)
					{
						self->ApplyWindowThemeName(hWndChild, L"");
						self->NormalizeFindDialogEditStyles(hWndChild);
					}
					else
					{
						self->ApplyExplorerTheme(hWndChild, self->m_isDarkThemeApplied);
					}
					if (self->m_fontUi.m_hFont != nullptr)
					{
						::SendMessageW(hWndChild, WM_SETFONT, reinterpret_cast<WPARAM>(static_cast<HFONT>(self->m_fontUi)), TRUE);
					}
					::SendMessageW(hWndChild, WM_THEMECHANGED, 0, 0);
				}
				return TRUE;
			},
			reinterpret_cast<LPARAM>(this));

		SyncFindDialogGroupBoxVisibility(hFindDlg);
		ApplyWindowDarkFrame(hFindDlg);
		::SendMessageW(hFindDlg, WM_THEMECHANGED, 0, 0);
		::RedrawWindow(hFindDlg, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
		DrawFindDialogGroupBoxOverlay(hFindDlg);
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
		m_isDarkThemeApplied = ShouldUseDarkTheme();
		if (m_isDarkThemeApplied)
		{
			m_viewTextColor = RGB(236, 240, 245);
			m_viewBackgroundColor = RGB(28, 31, 36);
			m_frameBackgroundColor = RGB(28, 31, 36);
			m_titleBarBackgroundColor = RGB(35, 39, 45);
			m_topBarBackgroundColor = RGB(35, 39, 45);
			m_topBarTextColor = RGB(236, 240, 245);
			m_topBarHoverColor = RGB(50, 56, 64);
			m_topBarPressedColor = RGB(60, 67, 76);
			m_topBarDividerColor = RGB(48, 54, 62);
			m_toolbarBackgroundColor = RGB(35, 39, 45);
			m_toolbarHoverColor = RGB(50, 56, 64);
			m_toolbarPressedColor = RGB(60, 67, 76);
			m_statusBarBackgroundColor = m_topBarBackgroundColor;
			m_statusBarDividerColor = RGB(48, 54, 62);
			m_statusBarTextColor = RGB(169, 180, 193);
			m_findPanelBackgroundColor = RGB(35, 39, 45);
			m_findPanelBorderColor = RGB(74, 76, 80);
			m_findPanelButtonHoverColor = RGB(64, 65, 68);
			m_findPanelButtonPressedColor = RGB(74, 76, 80);
			m_findPanelButtonTextColor = RGB(236, 236, 236);
			m_findPanelInputBackgroundColor = RGB(28, 31, 36);
			m_findPanelInputBorderColor = RGB(86, 88, 92);
			m_findPanelAccentColor = RGB(116, 193, 255);
			m_findPanelPopupBackgroundColor = RGB(43, 44, 47);
			m_findPanelPopupBorderColor = RGB(74, 76, 80);
			m_findPanelPopupHoverColor = RGB(62, 63, 66);
		}
		else
		{
			m_viewTextColor = ::GetSysColor(COLOR_WINDOWTEXT);
			m_viewBackgroundColor = ::GetSysColor(COLOR_WINDOW);
			m_frameBackgroundColor = RGB(245, 247, 250);
			m_titleBarBackgroundColor = RGB(245, 247, 250);
			m_topBarBackgroundColor = RGB(245, 247, 250);
			m_topBarTextColor = RGB(27, 34, 44);
			m_topBarHoverColor = RGB(231, 233, 238);
			m_topBarPressedColor = RGB(219, 223, 230);
			m_topBarDividerColor = RGB(208, 212, 219);
			m_toolbarBackgroundColor = RGB(245, 247, 250);
			m_toolbarHoverColor = RGB(226, 230, 238);
			m_toolbarPressedColor = RGB(214, 220, 232);
			m_statusBarBackgroundColor = m_topBarBackgroundColor;
			m_statusBarDividerColor = RGB(216, 220, 227);
			m_statusBarTextColor = RGB(83, 96, 114);
			m_findPanelBackgroundColor = RGB(244, 246, 250);
			m_findPanelBorderColor = RGB(205, 210, 219);
			m_findPanelButtonHoverColor = RGB(230, 235, 244);
			m_findPanelButtonPressedColor = RGB(220, 227, 239);
			m_findPanelButtonTextColor = RGB(52, 52, 52);
			m_findPanelInputBackgroundColor = RGB(255, 255, 255);
			m_findPanelInputBorderColor = RGB(189, 196, 209);
			m_findPanelAccentColor = RGB(0, 103, 184);
			m_findPanelPopupBackgroundColor = RGB(252, 253, 255);
			m_findPanelPopupBorderColor = RGB(205, 210, 219);
			m_findPanelPopupHoverColor = RGB(234, 239, 247);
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

		if (m_hWndStatusBar)
		{
			::SendMessageW(m_hWndStatusBar, SB_SETBKCOLOR, 0, static_cast<LPARAM>(m_statusBarBackgroundColor));
		}

		ApplyExplorerTheme(m_hWnd, m_isDarkThemeApplied);
		ApplyEditorViewTheme();
		NormalizeStatusBarStyles();
		ApplyStatusBarTheme();

		ApplyTitleBarTheme();
		ApplyPopupMenuTheme();
		ApplyFindDialogTheme();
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
				ApplyExplorerTheme(hWndEdit, m_isDarkThemeApplied);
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

	void EnsureTopBarAnimationTimer()
	{
		if (!m_hWnd || m_topBarAnimationTimerActive)
		{
			return;
		}

		if (::SetTimer(m_hWnd, kTopBarAnimationTimerId, kTopBarAnimationIntervalMs, nullptr) != 0)
		{
			m_topBarAnimationTimerActive = true;
		}
	}

	void StopTopBarAnimationTimer()
	{
		if (!m_hWnd || !m_topBarAnimationTimerActive)
		{
			return;
		}

		::KillTimer(m_hWnd, kTopBarAnimationTimerId);
		m_topBarAnimationTimerActive = false;
	}

	static bool StepBlendTowardsTarget(BYTE& blendValue, const BYTE targetValue)
	{
		if (blendValue == targetValue)
		{
			return false;
		}

		const BYTE step = static_cast<BYTE>((255 * kTopBarAnimationIntervalMs) / (std::max)(static_cast<int>(kTopBarAnimationDurationMs), 1));
		if (blendValue < targetValue)
		{
			const int next = (std::min)(static_cast<int>(targetValue), static_cast<int>(blendValue) + static_cast<int>(step));
			blendValue = static_cast<BYTE>(next);
		}
		else
		{
			const int next = (std::max)(static_cast<int>(targetValue), static_cast<int>(blendValue) - static_cast<int>(step));
			blendValue = static_cast<BYTE>(next);
		}
		return true;
	}

	void UpdateTopBarAnimationState()
	{
		const BYTE targetMenuBlend = (m_topMenuHoveredIndex >= 0 || m_topMenuPressedIndex >= 0) ? 255 : 0;
		const BYTE targetTitleBlend = (m_titleBarHoveredButtonIndex >= 0 || m_titleBarPressedButtonIndex >= 0) ? 255 : 0;

		const bool menuChanged = StepBlendTowardsTarget(m_topMenuHoverBlend, targetMenuBlend);
		const bool titleChanged = StepBlendTowardsTarget(m_titleBarHoverBlend, targetTitleBlend);
		if (menuChanged || titleChanged)
		{
			InvalidateTopBar();
		}

		const bool menuDone = (m_topMenuHoverBlend == targetMenuBlend);
		const bool titleDone = (m_titleBarHoverBlend == targetTitleBlend);
		if (menuDone && titleDone)
		{
			StopTopBarAnimationTimer();
		}
	}

	void EnsureFindPanelAnimationTimer()
	{
		if (!m_hWnd || m_findPanelAnimationTimerActive)
		{
			return;
		}

		if (::SetTimer(m_hWnd, kFindPanelAnimationTimerId, kFindPanelAnimationIntervalMs, nullptr) != 0)
		{
			m_findPanelAnimationTimerActive = true;
		}
	}

	void StopFindPanelAnimationTimer()
	{
		if (!m_hWnd || !m_findPanelAnimationTimerActive)
		{
			return;
		}

		::KillTimer(m_hWnd, kFindPanelAnimationTimerId);
		m_findPanelAnimationTimerActive = false;
	}

	void UpdateFindPanelAnimationState()
	{
		bool anyChanged = false;
		bool allDone = true;

		for (size_t i = 0; i < kFindPanelAnimatedButtonCount; ++i)
		{
			const HWND hWndButton = GetFindPanelAnimatedButtonByIndex(i);
			const bool isTrackedButton = hWndButton != nullptr && ::IsWindow(hWndButton) && ::IsWindowVisible(hWndButton);
			const BYTE hoverTarget = (isTrackedButton && hWndButton == m_hHotFindPanelButton) ? 255 : 0;
			const BYTE pressTarget = (isTrackedButton && hWndButton == m_hPressedFindPanelButton) ? 255 : 0;

			const bool hoverChanged = StepBlendTowardsTarget(m_findPanelButtonHoverBlends[i], hoverTarget);
			const bool pressChanged = StepBlendTowardsTarget(m_findPanelButtonPressBlends[i], pressTarget);
			if ((hoverChanged || pressChanged) && isTrackedButton)
			{
				::InvalidateRect(hWndButton, nullptr, FALSE);
				anyChanged = true;
			}

			if (m_findPanelButtonHoverBlends[i] != hoverTarget || m_findPanelButtonPressBlends[i] != pressTarget)
			{
				allDone = false;
			}
		}

		if (anyChanged && m_hFindPanelBackgroundHost != nullptr && ::IsWindowVisible(m_hFindPanelBackgroundHost))
		{
			::RedrawWindow(m_hFindPanelBackgroundHost, nullptr, nullptr, RDW_INVALIDATE | RDW_NOERASE | RDW_ALLCHILDREN);
		}

		if (allDone)
		{
			StopFindPanelAnimationTimer();
		}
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

	static COLORREF BlendColors(const COLORREF base, const COLORREF accent, const BYTE accentAlpha)
	{
		const BYTE baseAlpha = static_cast<BYTE>(255 - accentAlpha);
		const int r = (GetRValue(base) * baseAlpha + GetRValue(accent) * accentAlpha) / 255;
		const int g = (GetGValue(base) * baseAlpha + GetGValue(accent) * accentAlpha) / 255;
		const int b = (GetBValue(base) * baseAlpha + GetBValue(accent) * accentAlpha) / 255;
		return RGB(r, g, b);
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

	int GetCaptionButtonsReservedWidth(const int dpiX) const
	{
		return GetCaptionButtonWidthForDpi(dpiX) * kTitleBarButtonCount;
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

	void UpdateRoundedWindowRegion() const
	{
		if (!m_hWnd || !UseCustomTitleBar())
		{
			return;
		}

		if (::IsZoomed(m_hWnd) || ::IsIconic(m_hWnd))
		{
			::SetWindowRgn(m_hWnd, nullptr, TRUE);
			return;
		}

		RECT rcWindow{};
		if (!::GetWindowRect(m_hWnd, &rcWindow))
		{
			return;
		}

		const int windowWidth = rcWindow.right - rcWindow.left;
		const int windowHeight = rcWindow.bottom - rcWindow.top;
		if (windowWidth <= 0 || windowHeight <= 0)
		{
			return;
		}

		const UINT dpi = GetWindowDpiValue(m_hWnd);
		const int cornerRadius = (std::max)(MulDiv(12, static_cast<int>(dpi), 96), 8);
		HRGN hRoundedRegion = ::CreateRoundRectRgn(0, 0, windowWidth + 1, windowHeight + 1, cornerRadius, cornerRadius);
		if (hRoundedRegion == nullptr)
		{
			return;
		}

		if (!::SetWindowRgn(m_hWnd, hRoundedRegion, TRUE))
		{
			::DeleteObject(hRoundedRegion);
		}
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
		m_topMenuHoverBlend = 0;
		m_titleBarHoverBlend = 0;
		StopTopBarAnimationTimer();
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
				::GetMenuState(hSubMenu, ID_STEGANOS_PASSWORD_MANAGER, MF_BYCOMMAND) != static_cast<UINT>(-1) ||
				::GetMenuState(hSubMenu, ID_STEGANOS_SAFE, MF_BYCOMMAND) != static_cast<UINT>(-1);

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
			menuRight -= GetCaptionButtonsReservedWidth(dpiX) + MulDiv(8, dpiX, 96);
		}
		const int gap = MulDiv(8, dpiX, 96);
		const int iconSize = MulDiv(18, dpiX, 96);
		const int titleLeft = m_editorBaseMarginPx + iconSize + gap;
		const int titleLimit = (std::min)(static_cast<int>(rcClient.right / 4),
			menuRight - titleLeft - overflowWidth - 4 * gap);
		if (titleLimit > 0 && !m_topBarTitleText.empty())
		{
			SIZE size{};
			::GetTextExtentPoint32W(dc, m_topBarTitleText.c_str(), static_cast<int>(m_topBarTitleText.size()), &size);
			const int titleWidth = (std::min)(titleLimit, static_cast<int>(size.cx) + 1);
			m_topBarIconRect = { m_editorBaseMarginPx, 0, m_editorBaseMarginPx + iconSize, menuBottom };
			m_topBarTitleRect = { titleLeft, 0, titleLeft + titleWidth, menuBottom };
			leftPadding = titleLeft + titleWidth + 4 * gap;
		}
		menuRight = (std::max)(menuRight, leftPadding);

		const int availableWidth = menuRight - leftPadding;
		if (availableWidth > 0 && !measuredEntries.empty())
		{
			int fullWidth = 0;
			for (size_t i = 0; i < measuredEntries.size(); ++i)
			{
				if (i > 0)
				{
					fullWidth += itemSpacing;
				}
				fullWidth += measuredEntries[i].width;
			}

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
		RefreshToolbarLayout();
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

	void RefreshToolbarLayout()
	{
		m_toolbarCommandIds.clear();
		m_toolbarButtonRects.clear();
		m_toolbarButtonCaptions.clear();
		m_toolbarHoveredIndex = -1;
		m_toolbarPressedIndex = -1;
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

	HWND GetFindPanelAnimatedButtonByIndex(const size_t index) const
	{
		switch (index)
		{
		case 0: return m_hFindPanelToggleButton;
		case 1: return m_hFindPanelFindNextButton;
		case 2: return m_hFindPanelFindPrevButton;
		case 3: return m_hFindPanelOptionsButton;
		case 4: return m_hFindPanelCloseButton;
		case 5: return m_hFindPanelReplaceButton;
		case 6: return m_hFindPanelReplaceAllButton;
		case 7: return m_hFindPanelOptionMatchCaseButton;
		case 8: return m_hFindPanelOptionWrapButton;
		default: return nullptr;
		}
	}

	int GetFindPanelAnimatedButtonIndex(const HWND hWndButton) const
	{
		for (size_t i = 0; i < kFindPanelAnimatedButtonCount; ++i)
		{
			if (GetFindPanelAnimatedButtonByIndex(i) == hWndButton)
			{
				return static_cast<int>(i);
			}
		}

		return -1;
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
				self->UpdatePressedFindPanelButton(hWnd);
				break;
			case WM_LBUTTONUP:
			case WM_CAPTURECHANGED:
			case WM_CANCELMODE:
				if (self->m_hPressedFindPanelButton == hWnd)
				{
					self->UpdatePressedFindPanelButton(nullptr);
				}
				break;
			case WM_MOUSEMOVE:
			{
				self->UpdateHotFindPanelButton(hWnd);
				TRACKMOUSEEVENT tme{ sizeof(tme) };
				tme.dwFlags = TME_LEAVE;
				tme.hwndTrack = hWnd;
				::TrackMouseEvent(&tme);
				break;
			}
			case WM_MOUSELEAVE:
				if (self->m_hHotFindPanelButton == hWnd)
				{
					self->UpdateHotFindPanelButton(nullptr);
				}
				break;
			case WM_NCDESTROY:
				if (self->m_hHotFindPanelButton == hWnd)
				{
					self->m_hHotFindPanelButton = nullptr;
				}
				if (self->m_hPressedFindPanelButton == hWnd)
				{
					self->m_hPressedFindPanelButton = nullptr;
				}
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
		EnsureFindPanelAnimationTimer();
	}

	void UpdatePressedFindPanelButton(HWND hWndPressed)
	{
		if (hWndPressed != nullptr && !::IsWindow(hWndPressed))
		{
			hWndPressed = nullptr;
		}

		if (m_hPressedFindPanelButton == hWndPressed)
		{
			return;
		}

		const HWND hOldPressed = m_hPressedFindPanelButton;
		m_hPressedFindPanelButton = hWndPressed;
		if (hOldPressed != nullptr && ::IsWindow(hOldPressed))
		{
			::InvalidateRect(hOldPressed, nullptr, FALSE);
		}
		if (m_hPressedFindPanelButton != nullptr && ::IsWindow(m_hPressedFindPanelButton))
		{
			::InvalidateRect(m_hPressedFindPanelButton, nullptr, FALSE);
		}
		EnsureFindPanelAnimationTimer();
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

		const DWORD iconButtonStyle = WS_CHILD | BS_OWNERDRAW;
		const DWORD textButtonStyle = WS_CHILD | BS_OWNERDRAW;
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
			textButtonStyle,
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
			textButtonStyle,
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
			::SendMessageW(m_hFindPanelFindEdit, EM_SETCUEBANNER, 0, reinterpret_cast<LPARAM>(cue.c_str()));
			::SendMessageW(m_hFindPanelFindEdit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(inputMargin, inputMargin));
		}
		if (m_hFindPanelReplaceEdit != nullptr)
		{
			const std::wstring cue = GetFindPanelReplaceCueText();
			::SendMessageW(m_hFindPanelReplaceEdit, EM_SETCUEBANNER, 0, reinterpret_cast<LPARAM>(cue.c_str()));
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
		if (!m_hFindPanelFindEdit)
		{
			return;
		}

		const bool hasSearchText = ::GetWindowTextLengthW(m_hFindPanelFindEdit) > 0;
		if (m_hFindPanelFindNextButton != nullptr)
		{
			::EnableWindow(m_hFindPanelFindNextButton, hasSearchText ? TRUE : FALSE);
		}
		if (m_hFindPanelFindPrevButton != nullptr)
		{
			::EnableWindow(m_hFindPanelFindPrevButton, hasSearchText ? TRUE : FALSE);
		}
		if (m_hFindPanelReplaceButton != nullptr)
		{
			::EnableWindow(m_hFindPanelReplaceButton, hasSearchText ? TRUE : FALSE);
		}
		if (m_hFindPanelReplaceAllButton != nullptr)
		{
			::EnableWindow(m_hFindPanelReplaceAllButton, hasSearchText ? TRUE : FALSE);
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

	void UpdateFindPanelOptionsPopupVisibility()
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

		const bool showPopup = m_isFindPanelVisible && m_isFindPanelOptionsPopupVisible;
		setVisible(m_hFindPanelOptionsPopup, showPopup);
		setVisible(m_hFindPanelOptionMatchCaseButton, showPopup);
		setVisible(m_hFindPanelOptionWrapButton, showPopup);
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
		UpdateFindPanelOptionsPopupVisibility();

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
		const int areaTop = m_nTopBarHeight;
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
				SWP_NOACTIVATE | SWP_SHOWWINDOW);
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
			if (hPopupRegion != nullptr)
			{
				::SetWindowRgn(m_hFindPanelOptionsPopup, hPopupRegion, TRUE);
			}

			::SetWindowPos(m_hFindPanelOptionsPopup, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
			::SetWindowPos(m_hFindPanelOptionMatchCaseButton, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
			::SetWindowPos(m_hFindPanelOptionWrapButton, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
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
			const bool isVisible = ::IsWindowVisible(m_hWndStatusBar) != FALSE;
			if (m_isStatusBarVisible && !isVisible)
			{
				::ShowWindow(m_hWndStatusBar, SW_SHOWNOACTIVATE);
			}
			else if (!m_isStatusBarVisible && isVisible)
			{
				::ShowWindow(m_hWndStatusBar, SW_HIDE);
			}
			if (m_isStatusBarVisible)
			{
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
					const int profileWidth = (std::min)(clientWidth / 3, MulDiv(196, dpiX, 96));
					int rightEdges[kStatusBarParts]{ clientWidth - profileWidth, -1 };
					::SendMessageW(m_hWndStatusBar, SB_SETPARTS, kStatusBarParts, reinterpret_cast<LPARAM>(rightEdges));
				}
			}
		}

		LayoutFindPanelControls(rcClient, dpiX, dpiY);
		const int editTop = m_nTopBarHeight + GetFindPanelAreaHeightForDpi(dpiY) + m_editorBaseMarginPx;
		const int editLeft = 0;
		const int editRight = clientWidth;
		const int editBottom = clientHeight - statusHeight;
		const int editWidth = (std::max)(0, editRight - editLeft);
		const int editHeight = (std::max)(0, editBottom - editTop);
		::MoveWindow(m_view, editLeft, editTop, editWidth, editHeight, FALSE);
		UpdateEditorVerticalScrollbarVisibility();
		m_view.Invalidate();
		RefreshToolbarLayout();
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
			return m_isReplacePanelVisible ? L"\uE70D" : L"\uE70E";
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

		const auto drawInputFrame = [&](const RECT& rcFrame)
		{
			if (::IsRectEmpty(&rcFrame))
			{
				return;
			}

			HBRUSH hInputBrush = ::CreateSolidBrush(m_findPanelInputBackgroundColor);
			HPEN hInputPen = ::CreatePen(PS_SOLID, 1, m_findPanelInputBorderColor);
			HGDIOBJ hOldInputPen = hInputPen ? ::SelectObject(hdc, hInputPen) : nullptr;
			HGDIOBJ hOldInputBrush = hInputBrush ? ::SelectObject(hdc, hInputBrush) : nullptr;
			const int inputRadius = (std::max)(MulDiv(8, dpiX, 96), 7);
			::RoundRect(hdc, rcFrame.left, rcFrame.top, rcFrame.right - 1, rcFrame.bottom - 1, inputRadius, inputRadius);
			if (hOldInputBrush != nullptr)
			{
				::SelectObject(hdc, hOldInputBrush);
			}
			if (hOldInputPen != nullptr)
			{
				::SelectObject(hdc, hOldInputPen);
			}
			if (hInputPen != nullptr)
			{
				::DeleteObject(hInputPen);
			}
			if (hInputBrush != nullptr)
			{
				::DeleteObject(hInputBrush);
			}
		};

		drawInputFrame(m_findPanelFindEditFrameRect);
		if (m_isReplacePanelVisible)
		{
			drawInputFrame(m_findPanelReplaceEditFrameRect);
		}

		const HWND hFocus = ::GetFocus();
		const auto drawAccentLine = [&](const RECT& rcFrame)
		{
			if (::IsRectEmpty(&rcFrame))
			{
				return;
			}

			RECT rcAccent{
				rcFrame.left + 1,
				rcFrame.bottom - 3,
				rcFrame.right - 1,
				rcFrame.bottom - 1
			};
			HBRUSH hAccentBrush = ::CreateSolidBrush(m_findPanelAccentColor);
			if (hAccentBrush != nullptr)
			{
				::FillRect(hdc, &rcAccent, hAccentBrush);
				::DeleteObject(hAccentBrush);
			}
		};

		if (hFocus == m_hFindPanelFindEdit)
		{
			drawAccentLine(m_findPanelFindEditFrameRect);
		}
		else if (hFocus == m_hFindPanelReplaceEdit)
		{
			drawAccentLine(m_findPanelReplaceEditFrameRect);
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

		HBRUSH hFillBrush = ::CreateSolidBrush(m_findPanelPopupBackgroundColor);
		HPEN hBorderPen = ::CreatePen(PS_SOLID, 1, m_findPanelPopupBorderColor);
		HGDIOBJ hOldPen = hBorderPen ? ::SelectObject(hdc, hBorderPen) : nullptr;
		HGDIOBJ hOldBrush = hFillBrush ? ::SelectObject(hdc, hFillBrush) : nullptr;
		const int radius = (std::max)(MulDiv(12, ::GetDeviceCaps(hdc, LOGPIXELSX), 96), 8);
		::RoundRect(hdc, rcClient.left, rcClient.top, rcClient.right - 1, rcClient.bottom - 1, radius, radius);

		if (hOldBrush != nullptr)
		{
			::SelectObject(hdc, hOldBrush);
		}
		if (hOldPen != nullptr)
		{
			::SelectObject(hdc, hOldPen);
		}
		if (hBorderPen != nullptr)
		{
			::DeleteObject(hBorderPen);
		}
		if (hFillBrush != nullptr)
		{
			::DeleteObject(hFillBrush);
		}
	}

	bool DrawFindPanelButton(const DRAWITEMSTRUCT* pDrawItem) const
	{
		if (!pDrawItem || !pDrawItem->hDC || pDrawItem->CtlType != ODT_BUTTON || !IsFindPanelButtonControlId(pDrawItem->CtlID))
		{
			return false;
		}

		const bool isDisabled = (pDrawItem->itemState & ODS_DISABLED) != 0;
		const bool isPressed = (pDrawItem->itemState & ODS_SELECTED) != 0;
		const bool isHot =
			(pDrawItem->itemState & ODS_HOTLIGHT) != 0 ||
			pDrawItem->hwndItem == m_hHotFindPanelButton;
		const bool isPopupOptionButton = IsFindPanelPopupOptionButtonControlId(pDrawItem->CtlID);
		const bool isIconButton =
			!isPopupOptionButton &&
			pDrawItem->CtlID != kFindPanelReplaceButtonId &&
			pDrawItem->CtlID != kFindPanelReplaceAllButtonId;
		const int animatedButtonIndex = GetFindPanelAnimatedButtonIndex(pDrawItem->hwndItem);
		const BYTE hoverBlend = animatedButtonIndex >= 0
			? m_findPanelButtonHoverBlends[static_cast<size_t>(animatedButtonIndex)]
			: static_cast<BYTE>(isHot ? 255 : 0);
		const BYTE pressBlend = animatedButtonIndex >= 0
			? (std::max)(m_findPanelButtonPressBlends[static_cast<size_t>(animatedButtonIndex)], static_cast<BYTE>(isPressed ? 255 : 0))
			: static_cast<BYTE>(isPressed ? 255 : 0);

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

			if (pressBlend > 0 || hoverBlend > 0)
			{
				COLORREF hoverColor = BlendColors(m_findPanelPopupBackgroundColor, m_findPanelPopupHoverColor, hoverBlend);
				hoverColor = BlendColors(hoverColor, m_findPanelButtonPressedColor, pressBlend);
				HBRUSH hHoverBrush = ::CreateSolidBrush(hoverColor);
				HGDIOBJ hOldBrush = hHoverBrush ? ::SelectObject(hdc, hHoverBrush) : nullptr;
				HGDIOBJ hOldPen = ::SelectObject(hdc, ::GetStockObject(NULL_PEN));
				RECT rcHover = rc;
				::InflateRect(&rcHover, -1, 0);
				const int hoverRadius = (std::max)(MulDiv(8, ::GetDeviceCaps(hdc, LOGPIXELSX), 96), 6);
				::RoundRect(hdc, rcHover.left, rcHover.top, rcHover.right, rcHover.bottom, hoverRadius, hoverRadius);
				::SelectObject(hdc, hOldPen);
				if (hOldBrush != nullptr)
				{
					::SelectObject(hdc, hOldBrush);
				}
				if (hHoverBrush != nullptr)
				{
					::DeleteObject(hHoverBrush);
				}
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
			::SetTextColor(hdc, isDisabled ? BlendColors(m_findPanelButtonTextColor, m_findPanelPopupBackgroundColor, 96) : m_findPanelButtonTextColor);

			RECT rcText = rc;
			const int checkAreaWidth = MulDiv(32, ::GetDeviceCaps(hdc, LOGPIXELSX), 96);
			rcText.left += checkAreaWidth;
			rcText.right -= MulDiv(10, ::GetDeviceCaps(hdc, LOGPIXELSX), 96);
			::DrawTextW(hdc, caption, -1, &rcText, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX | DT_END_ELLIPSIS);

			if (IsFindPanelPopupOptionChecked(pDrawItem->CtlID))
			{
				RECT rcCheck = rc;
				rcCheck.left += MulDiv(8, ::GetDeviceCaps(hdc, LOGPIXELSX), 96);
				rcCheck.right = rcCheck.left + MulDiv(18, ::GetDeviceCaps(hdc, LOGPIXELSX), 96);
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

		COLORREF backgroundColor = m_findPanelBackgroundColor;
		COLORREF borderColor = m_findPanelBackgroundColor;
		COLORREF textColor = m_findPanelButtonTextColor;
		bool drawRoundedButton = false;

		if (isIconButton)
		{
			if (pressBlend > 0 || hoverBlend > 0)
			{
				backgroundColor = BlendColors(m_findPanelBackgroundColor, m_findPanelButtonHoverColor, hoverBlend);
				backgroundColor = BlendColors(backgroundColor, m_findPanelButtonPressedColor, pressBlend);
				const BYTE borderBlend = static_cast<BYTE>((std::max)(static_cast<int>(hoverBlend) / 2, static_cast<int>(pressBlend)));
				borderColor = BlendColors(m_findPanelBackgroundColor, m_findPanelInputBorderColor, borderBlend);
				drawRoundedButton = true;
			}
		}
		else
		{
			backgroundColor = m_findPanelInputBackgroundColor;
			borderColor = m_findPanelInputBorderColor;
			drawRoundedButton = true;
			backgroundColor = BlendColors(backgroundColor, m_findPanelButtonHoverColor, hoverBlend);
			backgroundColor = BlendColors(backgroundColor, m_findPanelButtonPressedColor, pressBlend);
			borderColor = BlendColors(borderColor, m_findPanelButtonHoverColor, static_cast<BYTE>(hoverBlend / 3));
			borderColor = BlendColors(borderColor, m_findPanelButtonPressedColor, static_cast<BYTE>(pressBlend / 2));
		}
		if (isDisabled)
		{
			textColor = m_isDarkThemeApplied ? RGB(132, 132, 132) : RGB(145, 145, 145);
			if (!isIconButton)
			{
				backgroundColor = m_isDarkThemeApplied ? m_findPanelInputBackgroundColor : RGB(238, 240, 245);
				borderColor = m_isDarkThemeApplied ? m_findPanelInputBorderColor : RGB(214, 218, 226);
			}
		}

		HBRUSH hBaseBrush = ::CreateSolidBrush(m_findPanelBackgroundColor);
		if (hBaseBrush != nullptr)
		{
			::FillRect(hdc, &rc, hBaseBrush);
			::DeleteObject(hBaseBrush);
		}
		HBRUSH hFillBrush = ::CreateSolidBrush(backgroundColor);
		if (drawRoundedButton)
		{
			HPEN hBorderPen = ::CreatePen(PS_SOLID, 1, borderColor);
			HGDIOBJ hOldPen = hBorderPen ? ::SelectObject(hdc, hBorderPen) : nullptr;
			HGDIOBJ hOldBrush = hFillBrush ? ::SelectObject(hdc, hFillBrush) : nullptr;
			const int radius = isIconButton
				? (std::max)(MulDiv(8, ::GetDeviceCaps(hdc, LOGPIXELSX), 96), 6)
				: (std::max)(MulDiv(8, ::GetDeviceCaps(hdc, LOGPIXELSX), 96), 7);
			::RoundRect(hdc, rc.left, rc.top, rc.right - 1, rc.bottom - 1, radius, radius);
			if (hOldBrush != nullptr)
			{
				::SelectObject(hdc, hOldBrush);
			}
			if (hOldPen != nullptr)
			{
				::SelectObject(hdc, hOldPen);
			}
			if (hBorderPen != nullptr)
			{
				::DeleteObject(hBorderPen);
			}
		}
		else
		{
			::FillRect(hdc, &rc, hFillBrush);
		}
		if (hFillBrush != nullptr)
		{
			::DeleteObject(hFillBrush);
		}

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

	int HitTestToolbarButton(const POINT ptClient) const
	{
		if (ptClient.y < 0 || ptClient.y >= m_nTopBarHeight)
		{
			return -1;
		}

		for (size_t i = 0; i < m_toolbarButtonRects.size(); ++i)
		{
			if (::PtInRect(&m_toolbarButtonRects[i], ptClient))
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
		const std::wstring themePrefix = GetThemeMenuCaption() + L": ";
		const std::wstring encryptionPrefix = GetEncryptionMenuCaption() + L": ";
		std::vector<CommandPaletteItem> items{
			{ ID_FILE_OPEN, filePrefix + GetCommandCaption(ID_FILE_OPEN, IDS_OPEN_DOCUMENT, L"Open"), L"open ln2 ctrl+o" },
			{ ID_FILE_SAVE, filePrefix + GetCommandCaption(ID_FILE_SAVE, IDS_SAVE_DOCUMENT, L"Save"), L"save ctrl+s" },
			{ ID_FILE_SAVE_AS, filePrefix + GetCommandCaption(ID_FILE_SAVE_AS, IDS_MENUITEM_SAVEAS, L"Save As"), L"save as" },
			{ ID_EDIT_FIND, editPrefix + GetCommandCaption(ID_EDIT_FIND, IDS_MENUITEM_FIND, L"Find"), L"find search ctrl+f" },
			{ ID_EDIT_FINDNEXT, editPrefix + GetCommandCaption(ID_EDIT_FINDNEXT, IDS_MENUITEM_FINDNEXT, L"Find Next"), L"find next f3" },
			{ ID_EDIT_FINDPREVIOUS, editPrefix + GetCommandCaption(ID_EDIT_FINDPREVIOUS, IDS_MENUITEM_FINDPREVIOUS, L"Find Previous"), L"find previous shift+f3" },
			{ ID_EDIT_REPLACE_PANEL, editPrefix + GetCommandCaption(ID_EDIT_REPLACE_PANEL, IDS_MENUITEM_REPLACE_PANEL, L"Replace"), L"replace ctrl+h" },
			{ ID_EDIT_SELECT_ALL, editPrefix + GetCommandCaption(ID_EDIT_SELECT_ALL, IDS_MENUITEM_SELECT_ALL, L"Select All"), L"select all ctrl+a" },
			{ ID_STEGANOS_PASSWORD_MANAGER, encryptionPrefix + GetEncryptionModernCaption(), L"encryption scrypt modern" },
			{ ID_STEGANOS_SAFE, encryptionPrefix + GetEncryptionCompatibilityCaption(), L"encryption pbkdf2 compatibility" },
			{ ID_THEME_SYSTEM, themePrefix + GetThemeSystemCaption(), L"theme system" },
			{ ID_THEME_LIGHT, themePrefix + GetThemeLightCaption(), L"theme light" },
			{ ID_THEME_DARK, themePrefix + GetThemeDarkCaption(), L"theme dark" },
			{ ID_APP_ABOUT, CleanCommandCaption(WSTR(ID_APP_ABOUT)), L"about help" }
		};
		return items;
	}

	void ShowCommandPalette()
	{
		if (!m_hWnd)
		{
			return;
		}

		CCommandPaletteDlg dlg;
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

	void ExecuteToolbarCommand(const int buttonIndex)
	{
		if (buttonIndex < 0 || buttonIndex >= static_cast<int>(m_toolbarCommandIds.size()))
		{
			return;
		}

		m_toolbarPressedIndex = buttonIndex;
		InvalidateTopBar();
		const UINT commandId = m_toolbarCommandIds[buttonIndex];
		if (commandId != 0)
		{
			::PostMessageW(m_hWnd, WM_COMMAND, MAKEWPARAM(commandId, 0), 0);
		}
		m_toolbarPressedIndex = -1;
		InvalidateTopBar();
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

	COLORREF GetTitleBarButtonFillColor(const int buttonIndex) const
	{
		const bool isHovered = buttonIndex == m_titleBarHoveredButtonIndex;
		const bool isPressed = buttonIndex == m_titleBarPressedButtonIndex;
		if (buttonIndex == kTitleBarButtonClose)
		{
			if (isPressed)
			{
				return m_isDarkThemeApplied ? RGB(168, 42, 32) : RGB(196, 58, 46);
			}
			if (isHovered)
			{
				return BlendColors(
					m_titleBarBackgroundColor,
					RGB(196, 43, 28),
					static_cast<BYTE>(MulDiv(255, m_titleBarHoverBlend, 255)));
			}
			return m_titleBarBackgroundColor;
		}

		if (isPressed)
		{
			return BlendColors(m_titleBarBackgroundColor, m_topBarTextColor, m_isDarkThemeApplied ? 48 : 30);
		}
		if (isHovered)
		{
			const BYTE hoverBlend = static_cast<BYTE>(MulDiv(m_isDarkThemeApplied ? 28 : 18, m_titleBarHoverBlend, 255));
			return BlendColors(m_titleBarBackgroundColor, m_topBarTextColor, hoverBlend);
		}
		return m_titleBarBackgroundColor;
	}

	COLORREF GetTitleBarButtonGlyphColor(const int buttonIndex) const
	{
		if (buttonIndex == kTitleBarButtonClose &&
			(buttonIndex == m_titleBarHoveredButtonIndex || buttonIndex == m_titleBarPressedButtonIndex))
		{
			return RGB(255, 255, 255);
		}
		return m_topBarTextColor;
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

		if (UseCustomTitleBar() && !::IsRectEmpty(&m_topBarTitleRect))
		{
			const int dpiX = static_cast<int>(GetWindowDpiValue(m_hWnd));
			const int gap = MulDiv(8, dpiX, 96);
			const auto oldFont = ::SelectObject(hdc, GetToolbarIconFontHandle());
			::SetTextColor(hdc, m_findPanelAccentColor);
			::DrawTextW(hdc, m_password.empty() || (m_passwordChanged && m_text.empty()) ? L"\uE785" : L"\uE72E",
				1, &m_topBarIconRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
			::SelectObject(hdc, oldFont);
			if (m_titleModified)
			{
				const int radius = MulDiv(3, dpiX, 96);
				const int x = m_topBarTitleRect.right + gap;
				const int y = m_topBarTitleRect.bottom / 2;
				CBrush dot;
				dot.CreateSolidBrush(m_findPanelAccentColor);
				const auto brush = ::SelectObject(hdc, dot);
				const auto pen = ::SelectObject(hdc, ::GetStockObject(NULL_PEN));
				::Ellipse(hdc, x - radius, y - radius, x + radius, y + radius);
				::SelectObject(hdc, pen);
				::SelectObject(hdc, brush);
			}
			const int divider = m_topBarTitleRect.right + 3 * gap;
			RECT separator{ divider, m_nTopBarHeight / 3, divider + 1, m_nTopBarHeight * 2 / 3 };
			::SetDCBrushColor(hdc, m_topBarDividerColor);
			::FillRect(hdc, &separator, static_cast<HBRUSH>(::GetStockObject(DC_BRUSH)));
			RECT rcTitleText = m_topBarTitleRect;
			::SetTextColor(hdc, m_topBarTextColor);
			::DrawTextW(
				hdc,
				m_topBarTitleText.c_str(),
				-1,
				&rcTitleText,
				DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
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
			const std::wstring caption = (i < m_topMenuCaptions.size()) ? m_topMenuCaptions[i] : L"";
			RECT rcHighlight = rcButton;
			::InflateRect(&rcHighlight, -MulDiv(4, GetDeviceCaps(hdc, LOGPIXELSX), 96), -MulDiv(4, GetDeviceCaps(hdc, LOGPIXELSX), 96));
			const int radius = (std::max)(MulDiv(6, GetDeviceCaps(hdc, LOGPIXELSX), 96), 4);

			if (static_cast<int>(i) == m_topMenuPressedIndex)
			{
				CBrush pressedBrush;
				pressedBrush.CreateSolidBrush(m_topBarPressedColor);
				CPen pressedPen;
				pressedPen.CreatePen(PS_SOLID, 1, BlendColors(m_topBarPressedColor, m_topBarDividerColor, 72));
				const HGDIOBJ oldBrush = ::SelectObject(hdc, pressedBrush);
				const HGDIOBJ oldPen = ::SelectObject(hdc, pressedPen);
				::RoundRect(hdc, rcHighlight.left, rcHighlight.top, rcHighlight.right, rcHighlight.bottom, radius, radius);
				::SelectObject(hdc, oldPen);
				::SelectObject(hdc, oldBrush);
			}
			else if (static_cast<int>(i) == m_topMenuHoveredIndex)
			{
				const COLORREF hoverFill = BlendColors(m_topBarBackgroundColor, m_topBarHoverColor, m_topMenuHoverBlend);
				CBrush hoverBrush;
				hoverBrush.CreateSolidBrush(hoverFill);
				CPen hoverPen;
				hoverPen.CreatePen(PS_SOLID, 1, BlendColors(hoverFill, m_topBarDividerColor, 64));
				const HGDIOBJ oldBrush = ::SelectObject(hdc, hoverBrush);
				const HGDIOBJ oldPen = ::SelectObject(hdc, hoverPen);
				::RoundRect(hdc, rcHighlight.left, rcHighlight.top, rcHighlight.right, rcHighlight.bottom, radius, radius);
				::SelectObject(hdc, oldPen);
				::SelectObject(hdc, oldBrush);
			}

			::SetTextColor(hdc, m_topBarTextColor);
			::DrawTextW(
				hdc,
				caption.c_str(),
				static_cast<int>(caption.size()),
				&rcButton,
				DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_HIDEPREFIX | DT_END_ELLIPSIS);
		}

		HFONT hOldToolbarFont = nullptr;
		if (!m_toolbarButtonRects.empty())
		{
			hOldToolbarFont = reinterpret_cast<HFONT>(::SelectObject(hdc, GetUiFontHandle()));
		}
		for (size_t i = 0; i < m_toolbarButtonRects.size(); ++i)
		{
			RECT rcButton = m_toolbarButtonRects[i];
			const std::wstring caption = (i < m_toolbarButtonCaptions.size()) ? m_toolbarButtonCaptions[i] : L"";
			if (static_cast<int>(i) == m_toolbarPressedIndex)
			{
				CBrush pressedBrush;
				pressedBrush.CreateSolidBrush(m_toolbarPressedColor);
				::FillRect(hdc, &rcButton, pressedBrush);
			}
			else if (static_cast<int>(i) == m_toolbarHoveredIndex)
			{
				CBrush hoverBrush;
				hoverBrush.CreateSolidBrush(m_toolbarHoverColor);
				::FillRect(hdc, &rcButton, hoverBrush);
			}
			::SetTextColor(hdc, m_topBarTextColor);
			::DrawTextW(hdc, caption.c_str(), static_cast<int>(caption.size()), &rcButton, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_HIDEPREFIX);
		}
		if (hOldToolbarFont != nullptr)
		{
			::SelectObject(hdc, hOldToolbarFont);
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
		const int dpi = static_cast<int>(GetWindowDpiValue(m_hWnd));
		const RECT headerInset{ 0, m_nTopBarHeight, rcClient.right,
			m_nTopBarHeight + GetFindPanelAreaHeightForDpi(dpi) + m_editorBaseMarginPx };
		RECT paintInset{};
		if (m_viewBackgroundBrush.m_hBrush && ::IntersectRect(&paintInset, &headerInset, &ps.rcPaint))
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
		const int hoveredMenuIndex = HitTestTopMenuButton(pt);
		const int hoveredToolbarIndex = HitTestToolbarButton(pt);
		if (hoveredTitleButtonIndex != m_titleBarHoveredButtonIndex ||
			hoveredMenuIndex != m_topMenuHoveredIndex ||
			hoveredToolbarIndex != m_toolbarHoveredIndex)
		{
			m_titleBarHoveredButtonIndex = hoveredTitleButtonIndex;
			m_topMenuHoveredIndex = hoveredMenuIndex;
			m_toolbarHoveredIndex = hoveredToolbarIndex;
			EnsureTopBarAnimationTimer();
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

		if (m_titleBarHoveredButtonIndex != -1 || m_topMenuHoveredIndex != -1 || m_toolbarHoveredIndex != -1)
		{
			m_titleBarHoveredButtonIndex = -1;
			m_topMenuHoveredIndex = -1;
			m_toolbarHoveredIndex = -1;
			EnsureTopBarAnimationTimer();
			InvalidateTopBar();
		}
		bHandled = FALSE;
		return 0;
	}

	LRESULT OnTimer(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& bHandled)
	{
		if (wParam == kUndoTimer)
		{
			FinishTyping();
			return 0;
		}
		if (wParam == kTopBarAnimationTimerId)
		{
			UpdateTopBarAnimationState();
			return 0;
		}
		if (wParam == kFindPanelAnimationTimerId)
		{
			UpdateFindPanelAnimationState();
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
			::SetCapture(m_hWnd);
			EnsureTopBarAnimationTimer();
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
			if (::GetCapture() == m_hWnd)
			{
				::ReleaseCapture();
			}
			EnsureTopBarAnimationTimer();
			InvalidateTopBar();
			if (releasedButtonIndex == pressedButtonIndex)
			{
				ExecuteTitleBarButtonCommand(releasedButtonIndex);
				return 0;
			}
		}

		const int toolbarIndex = HitTestToolbarButton(pt);
		if (toolbarIndex >= 0)
		{
			ExecuteToolbarCommand(toolbarIndex);
			return 0;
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

	LRESULT OnContextMenu(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled)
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

	LRESULT OnCancelMode(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled)
	{
		if (m_titleBarPressedButtonIndex != -1)
		{
			m_titleBarPressedButtonIndex = -1;
			if (::GetCapture() == m_hWnd)
			{
				::ReleaseCapture();
			}
			InvalidateTopBar();
		}
		if (m_topMenuPressedIndex != -1)
		{
			m_topMenuPressedIndex = -1;
			m_topMenuHoveredIndex = -1;
			InvalidateTopBar();
		}
		bHandled = FALSE;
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
		if (!m_isStatusBarVisible)
		{
			if (::IsWindowVisible(m_hWndStatusBar))
			{
				::ShowWindow(m_hWndStatusBar, SW_HIDE);
			}
			return;
		}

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
		StopTopBarAnimationTimer();
		bHandled = TRUE;
		return 0;
	}

	LRESULT OnExitMenuLoop(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled)
	{
		m_isMenuPopupTracking = false;
		EnsureStatusBarVisibleInPartsMode();
		UpdateStatusBar(false);
		bHandled = TRUE;
		return 0;
	}

	LRESULT OnMenuSelect(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled)
	{
		if (!m_isMenuPopupTracking)
		{
			EnsureStatusBarVisibleInPartsMode();
			UpdateStatusBar(false);
		}
		bHandled = TRUE;
		return 0;
	}

	void SetViewTextWithoutTracking(const std::string& text)
	{
		m_ignoreEditNotifications = true;
		m_view.SetWindowText(utf8_to_wstring(text).c_str());
		m_view.SetModify(FALSE);
		m_ignoreEditNotifications = false;
	}

// Handler prototypes (uncomment arguments if needed):
//	LRESULT MessageHandler(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& /*bHandled*/)
//	LRESULT CommandHandler(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
//	LRESULT NotifyHandler(int /*idCtrl*/, LPNMHDR /*pnmh*/, BOOL& /*bHandled*/)

	void UpdateStatusBar(const bool refreshEditorScrollbar = true)
	{
		if (!m_view.m_hWnd)
		{
			return;
		}
		const int length = m_view.GetWindowTextLength();
		UpdateDocumentState(length);
		if (refreshEditorScrollbar)
		{
			UpdateEditorVerticalScrollbarVisibility(false);
		}
		if (!m_hWndStatusBar || !m_isStatusBarVisible || m_statsFormat.empty())
		{
			return;
		}
		DWORD start = 0;
		::SendMessageW(m_hWndClient, EM_GETSEL, reinterpret_cast<WPARAM>(&start), 0);
		const int lines = static_cast<int>(::SendMessageW(m_hWndClient, EM_GETLINECOUNT, 0, 0));
		const int line = static_cast<int>(::SendMessageW(m_hWndClient, EM_LINEFROMCHAR, start, 0));
		const int offset = static_cast<int>(::SendMessageW(m_hWndClient, EM_LINEINDEX, static_cast<WPARAM>(line), 0));
		const int column = (std::max)(0, static_cast<int>(start) - offset);
		wchar_t stats[192]{};
		swprintf_s(stats, m_statsFormat.c_str(), lines, length, line + 1, column + 1);
		const wchar_t* profile = m_kdfMode == AESLayer::KdfMode::Scrypt
			? L"scrypt    \u00B7    UTF-8" : L"PBKDF2-SHA256    \u00B7    UTF-8";
		const wchar_t* values[kStatusBarParts]{ stats, profile };
		for (int i = 0; i < kStatusBarParts; ++i)
		{
			if (m_statusBarPartTexts[i] != values[i])
			{
				m_statusBarPartTexts[i] = values[i];
				::SendMessageW(m_hWndStatusBar, SB_SETTEXTW, static_cast<WPARAM>(i | SBT_OWNERDRAW | SBT_NOBORDERS),
					reinterpret_cast<LPARAM>(m_statusBarPartTexts[i].c_str()));
			}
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
		default:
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

		CClientDC dc(*this);
		m_fontEdit.DeleteObject();
		m_fontEdit.CreateFont(
			-MulDiv(m_nFontSize, GetDeviceCaps(dc, LOGPIXELSY), 72),
			0,
			0,
			0,
			FW_NORMAL,
			FALSE,
			FALSE,
			FALSE,
			DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS,
			CLIP_DEFAULT_PRECIS,
			DEFAULT_QUALITY,
			DEFAULT_PITCH,
			utf8_to_wstring(m_strFontName).c_str());

		ATLASSERT(m_fontEdit);
		m_view.SetFont(m_fontEdit);

		// set left and right margins
		auto dpi = GetDeviceCaps(dc, LOGPIXELSY);
		const int margin = MulDiv(20, dpi, 96);
		m_editorBaseMarginPx = margin;
		m_view.SetMargins(margin, margin);
		UpdateEditorVerticalScrollbarVisibility();

		UpdateStatusBar(false);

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

		CClientDC dc(*this);
		m_fontEdit.DeleteObject();
		m_fontEdit.CreateFont(
			-MulDiv(m_nFontSize, GetDeviceCaps(dc, LOGPIXELSY), 72),
			0,
			0,
			0,
			FW_NORMAL,
			FALSE,
			FALSE,
			FALSE,
			DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS,
			CLIP_DEFAULT_PRECIS,
			DEFAULT_QUALITY,
			DEFAULT_PITCH,
			utf8_to_wstring(m_strFontName).c_str());

		ATLASSERT(m_fontEdit);
		m_view.SetFont(m_fontEdit);

		// set left and right margins
		auto dpi = GetDeviceCaps(dc, LOGPIXELSY);
		const int margin = MulDiv(20, dpi, 96);
		m_editorBaseMarginPx = margin;
		m_view.SetMargins(margin, margin);
		UpdateEditorVerticalScrollbarVisibility();
		
		UpdateStatusBar(false);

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
		/*menu.CheckMenuItem(LANG_ENGLISH, MF_UNCHECKED);
		menu.CheckMenuItem(LANG_GERMAN, MF_UNCHECKED);
		menu.CheckMenuItem(LANG_FRENCH, MF_UNCHECKED);
		menu.CheckMenuItem(LANG_SPANISH, MF_UNCHECKED);
		menu.CheckMenuItem(LANG_PORTUGUESE, MF_UNCHECKED);
		menu.CheckMenuItem(LANG_ITALIAN, MF_UNCHECKED);
		menu.CheckMenuItem(LANG_DUTCH, MF_UNCHECKED);
		menu.CheckMenuItem(LANG_POLISH, MF_UNCHECKED);
		menu.CheckMenuItem(LANG_RUSSIAN, MF_UNCHECKED);
		menu.CheckMenuItem(LANG_SWEDISH, MF_UNCHECKED);*/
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
		RefreshToolbarLayout();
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
		RefreshToolbarLayout();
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

	LRESULT OnDrawItem(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM lParam, BOOL& bHandled)
	{
		const auto* pDrawItem = reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
		if (!pDrawItem || !pDrawItem->hDC)
		{
			bHandled = FALSE;
			return 0;
		}
		if (DrawFindPanelButton(pDrawItem))
		{
			bHandled = TRUE;
			return TRUE;
		}
		if (m_hWndStatusBar == nullptr)
		{
			bHandled = FALSE;
			return 0;
		}
		const UINT statusBarCtlId = static_cast<UINT>(::GetDlgCtrlID(m_hWndStatusBar));
		const bool isStatusDraw =
			pDrawItem->hwndItem == m_hWndStatusBar ||
			pDrawItem->CtlID == statusBarCtlId;
		if (!isStatusDraw)
		{
			bHandled = FALSE;
			return 0;
		}
		const RECT rcItem = pDrawItem->rcItem;
		const int width = rcItem.right - rcItem.left;
		const int height = rcItem.bottom - rcItem.top;
		if (width <= 0 || height <= 0)
		{
			bHandled = TRUE;
			return TRUE;
		}

		const int partIndex = static_cast<int>(pDrawItem->itemID);
		const wchar_t* renderText = L"";
		if (partIndex >= 0 && partIndex < kStatusBarParts)
		{
			renderText = m_statusBarPartTexts[partIndex].c_str();
		}

		const auto drawStatusPart = [&](HDC targetHdc, const RECT& rcTarget)
			{
				if (m_statusBarBackgroundBrush.m_hBrush)
				{
					::FillRect(targetHdc, &rcTarget, m_statusBarBackgroundBrush.m_hBrush);
				}
				else
				{
					CBrush statusBrush;
					statusBrush.CreateSolidBrush(m_statusBarBackgroundColor);
					::FillRect(targetHdc, &rcTarget, statusBrush);
				}

				RECT divider{ rcTarget.left, rcTarget.top, rcTarget.right, rcTarget.top + 1 };
				::SetDCBrushColor(targetHdc, m_statusBarDividerColor);
				::FillRect(targetHdc, &divider, static_cast<HBRUSH>(::GetStockObject(DC_BRUSH)));
				HFONT hOldFont = reinterpret_cast<HFONT>(::SelectObject(targetHdc, GetUiFontHandle()));
				::SetBkMode(targetHdc, TRANSPARENT);
				::SetTextColor(targetHdc, m_statusBarTextColor);
				RECT rcText = rcTarget;
				if (partIndex == 0)
				{
					rcText.left += m_editorBaseMarginPx;
				}
				else
				{
					rcText.right -= m_editorBaseMarginPx;
				}
				::DrawTextW(targetHdc, renderText, -1, &rcText,
					DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX | (partIndex == 0 ? DT_LEFT : DT_RIGHT));
				if (hOldFont != nullptr)
				{
					::SelectObject(targetHdc, hOldFont);
				}
			};

		HDC hdc = pDrawItem->hDC;
		POINT viewportOrigin{};
		::GetViewportOrgEx(hdc, &viewportOrigin);
		const int destX = rcItem.left - viewportOrigin.x;
		const int destY = rcItem.top - viewportOrigin.y;

		HDC hdcMem = ::CreateCompatibleDC(hdc);
		HBITMAP hbmMem = nullptr;
		HGDIOBJ hOldBitmap = nullptr;
		bool didBufferedPaint = false;

		if (hdcMem != nullptr)
		{
			hbmMem = ::CreateCompatibleBitmap(hdc, width, height);
			if (hbmMem != nullptr)
			{
				hOldBitmap = ::SelectObject(hdcMem, hbmMem);
				const RECT rcLocal{ 0, 0, width, height };
				drawStatusPart(hdcMem, rcLocal);
				::BitBlt(hdc, destX, destY, width, height, hdcMem, 0, 0, SRCCOPY);
				didBufferedPaint = true;
			}
		}

		if (!didBufferedPaint)
		{
			drawStatusPart(hdc, rcItem);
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

		bHandled = TRUE;
		return TRUE;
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

	void SetLanguage(int langid)
	{
		// set UI language
		m_nLanguage = langid;
		if (langid != 0)
		{
			const auto langIt = m_languages.find(static_cast<WORD>(langid));
			if (langIt != m_languages.end())
			{
				DWORD dwLanguagesSet = 1;
				SetProcessPreferredUILanguages(MUI_LANGUAGE_NAME, langIt->second.c_str(), &dwLanguagesSet);
			}
		}
	}

		LRESULT OnDropFiles(UINT /*uMsg*/, WPARAM wParam, LPARAM /*lParam*/, BOOL& /*bHandled*/)
		{
			HDROP hDrop = reinterpret_cast<HDROP>(wParam);
			const UINT uFileCount = DragQueryFileW(hDrop, 0xFFFFFFFF, nullptr, 0);
			if (uFileCount == 1)
			{
				const UINT length = DragQueryFileW(hDrop, 0, nullptr, 0);
				std::wstring path(length + 1, L'\0');
				path.resize(DragQueryFileW(hDrop, 0, path.data(), length + 1));
				if (LockNote::Core::FileDocumentService::HasModernDocumentExtension(path))
				{
					DragFinish(hDrop);
					if (!OpenDocumentWindow(path))
					{
						Utils::MessageBox(*this, WSTR(IDS_OPEN_FAILED), MB_OK | MB_ICONERROR);
					}
					return 0;
				}
			}
			const int nResult = Utils::MessageBox(*this, WSTR(IDS_ASK_CONVERT_FILES), MB_YESNO | MB_ICONQUESTION);
			if (nResult == IDYES)
			{
				int nConverted = 0;
				std::string encryptPassword;
				for (UINT uIndex = 0; uIndex < uFileCount; ++uIndex)
				{
					const UINT uLength = DragQueryFileW(hDrop, uIndex, nullptr, 0);
					std::wstring fileBuffer(static_cast<size_t>(uLength) + 1, L'\0');
					DragQueryFileW(hDrop, uIndex, fileBuffer.data(), uLength + 1);
					const std::string filename = wstring_to_utf8(fileBuffer.data());

					if (HasExtension(filename, ".txt"))
					{
						std::string newfilename = filename.substr(0, filename.size() - 4);
						newfilename += ".exe";
						std::string text;
						std::string password;
						if (LoadTextFromFile(filename, text, password) && SaveTextToFile(newfilename, text, encryptPassword))
						{
							++nConverted;
						}
					}
					else
					{
						std::array<char, 512> message{};
						sprintf_s(message.data(), message.size(), STR(IDS_CANT_CONVERT).c_str(), filename.c_str());
						Utils::MessageBox(*this, utf8_to_wstring(message.data()), MB_OK | MB_ICONERROR);
					}
				}

				if (nConverted)
				{
					std::array<char, 256> message{};
					sprintf_s(message.data(), message.size(), STR(IDS_CONVERT_DONE).c_str(), nConverted);
					Utils::MessageBox(*this, utf8_to_wstring(message.data()), MB_OK | MB_ICONINFORMATION);
				}
			}

			DragFinish(hDrop);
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
			Utils::MessageBox(*this, WSTR(IDS_OPEN_FAILED), MB_OK | MB_ICONERROR);
		}
		return 0;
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
				Utils::MessageBox(*this, WSTR(IDS_DOCUMENT_CHANGED), MB_OK | MB_ICONWARNING);
				return false;
			}
		}
		if (!saved)
		{
			Utils::MessageBox(*this, WSTR(IDS_SAVE_FAILED), MB_OK | MB_ICONERROR);
			return false;
		}
		if (text.empty() && m_documentPath.empty())
		{
			CryptoPP::SecureWipeBuffer(m_password.data(), m_password.size());
			m_password.clear();
		}
		m_text = text;
		FinishTyping();
		m_passwordChanged = m_kdfChanged = m_bTraitsChanged = false;
		m_view.SetModify(FALSE);
		UpdateStatusBar();
		return true;
	}

	LRESULT OnFileSave(WORD, WORD, HWND, BOOL&)
	{
		const auto text = GetText();
		if (text != m_text || m_passwordChanged || m_kdfChanged || (m_documentPath.empty() && m_bTraitsChanged))
		{
			SaveCurrentDocument(text);
		}
		return 0;
	}

	LRESULT OnFileSaveAs(WORD, WORD, HWND, BOOL&)
	{
		CFileDialog dlg(FALSE, L"ln2", nullptr, OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR,
			L"LockNote (*.ln2)\0*.ln2\0LockNote (*.exe)\0*.exe\0UTF-8 (*.txt)\0*.txt\0", *this);
		if (dlg.DoModal() != IDOK)
		{
			return 0;
		}
		const std::wstring path = dlg.m_szFileName;
		const std::string name = wstring_to_utf8(path);
		const auto text = GetText();
		const bool modern = LockNote::Core::FileDocumentService::HasModernDocumentExtension(path);
		const bool plaintext = HasExtension(name, ".txt");
		const bool executable = HasExtension(name, ".exe");
		if ((!modern && !plaintext && !executable) || _wcsicmp(path.c_str(), m_modulePath.c_str()) == 0 ||
			(!m_documentPath.empty() && _wcsicmp(path.c_str(), m_documentPath.c_str()) == 0))
		{
			Utils::MessageBox(*this, WSTR(IDS_SAVE_FAILED), MB_OK | MB_ICONERROR);
			return 0;
		}
		if (plaintext && Utils::MessageBox(*this, WSTR(IDS_EXPORT_PLAINTEXT),
			MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES)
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
			Utils::MessageBox(*this, WSTR(IDS_SAVE_FAILED), MB_OK | MB_ICONERROR);
		}
		return 0;
	}

	LRESULT OnClose(UINT, WPARAM, LPARAM, BOOL& bHandled)
	{
		bHandled = TRUE;
		CaptureCurrentWindowSizeIfRestored();
		const auto text = GetText();
		if (m_text != text || m_passwordChanged || (m_kdfChanged && !m_password.empty()))
		{
			const int choice = Utils::MessageBox(*this, WSTR(IDS_SAVE_CHANGES), MB_YESNOCANCEL | MB_ICONQUESTION);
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

	void RebuildScaledUiForDpi(const int dpi)
	{
		const int safeDpi = (std::max)(dpi, 96);
		m_nTopTitleBarHeight = MulDiv(44, safeDpi, 96);
		m_nTopMenuHeight = m_nTopTitleBarHeight;
		m_nToolbarHeight = 0;
		m_nTopBarHeight = m_nTopTitleBarHeight;

		const wchar_t* uiFontFace = IsFontFaceAvailable(L"Segoe UI Variable Text") ? L"Segoe UI Variable Text" : L"Segoe UI";
		if (m_fontUi.m_hFont)
		{
			m_fontUi.DeleteObject();
		}
		m_fontUi.CreateFont(
			-MulDiv(9, safeDpi, 72),
			0,
			0,
			0,
			FW_NORMAL,
			FALSE,
			FALSE,
			FALSE,
			DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS,
			CLIP_DEFAULT_PRECIS,
			CLEARTYPE_QUALITY,
			DEFAULT_PITCH,
			uiFontFace);
		if (m_fontToolbarIcons.m_hFont)
		{
			m_fontToolbarIcons.DeleteObject();
		}
		m_fontToolbarIcons.CreateFont(
			-MulDiv(11, safeDpi, 72),
			0,
			0,
			0,
			FW_NORMAL,
			FALSE,
			FALSE,
			FALSE,
			DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS,
			CLIP_DEFAULT_PRECIS,
			CLEARTYPE_QUALITY,
			DEFAULT_PITCH,
			L"Segoe MDL2 Assets");
		if (m_fontTitleBarIcons.m_hFont)
		{
			m_fontTitleBarIcons.DeleteObject();
		}
		m_fontTitleBarIcons.CreateFont(
			-MulDiv(8, safeDpi, 72),
			0,
			0,
			0,
			FW_NORMAL,
			FALSE,
			FALSE,
			FALSE,
			DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS,
			CLIP_DEFAULT_PRECIS,
			CLEARTYPE_QUALITY,
			DEFAULT_PITCH,
			L"Segoe MDL2 Assets");
		if (m_fontFindPanelText.m_hFont)
		{
			m_fontFindPanelText.DeleteObject();
		}
		m_fontFindPanelText.CreateFont(
			-MulDiv(11, safeDpi, 72),
			0,
			0,
			0,
			FW_NORMAL,
			FALSE,
			FALSE,
			FALSE,
			DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS,
			CLIP_DEFAULT_PRECIS,
			CLEARTYPE_QUALITY,
			DEFAULT_PITCH,
			uiFontFace);
		if (m_fontFindPanelIcons.m_hFont)
		{
			m_fontFindPanelIcons.DeleteObject();
		}
		m_fontFindPanelIcons.CreateFont(
			-MulDiv(12, safeDpi, 72),
			0,
			0,
			0,
			FW_NORMAL,
			FALSE,
			FALSE,
			FALSE,
			DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS,
			CLIP_DEFAULT_PRECIS,
			CLEARTYPE_QUALITY,
			DEFAULT_PITCH,
			L"Segoe MDL2 Assets");
		if (m_fontEdit.m_hFont)
		{
			m_fontEdit.DeleteObject();
		}
		m_fontEdit.CreateFont(
			-MulDiv(m_nFontSize, safeDpi, 72),
			0,
			0,
			0,
			FW_NORMAL,
			FALSE,
			FALSE,
			FALSE,
			DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS,
			CLIP_DEFAULT_PRECIS,
			DEFAULT_QUALITY,
			DEFAULT_PITCH,
			utf8_to_wstring(m_strFontName).c_str());

		if (m_hWndStatusBar != nullptr && m_fontUi.m_hFont != nullptr)
		{
			::SendMessageW(m_hWndStatusBar, WM_SETFONT, reinterpret_cast<WPARAM>(static_cast<HFONT>(m_fontUi)), TRUE);
			::SendMessageW(m_hWndStatusBar, SB_SETMINHEIGHT, static_cast<WPARAM>(MulDiv(28, safeDpi, 96)), 0);
		}
		if (m_view.m_hWnd != nullptr && m_fontEdit.m_hFont != nullptr)
		{
			m_view.SetFont(m_fontEdit);
		}

		const int margin = MulDiv(20, safeDpi, 96);
		m_editorBaseMarginPx = margin;
		m_view.SetMargins(margin, margin);

		ApplyFindPanelFontsAndTexts();
		UpdateFindPanelButtonsEnabledState();
		UpdateEditorVerticalScrollbarVisibility();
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
		ApplyTheme();
		UpdateWindowFrameStyle();
		UpdateCustomChromeFrame();
		RefreshToolbarLayout();
		RefreshTopMenuLayout();
		LayoutMainControls();
		UpdateStatusBar();
		::RedrawWindow(m_hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE | RDW_ALLCHILDREN);

		bHandled = TRUE;
		return 0;
	}

	LRESULT OnActivate(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled)
	{
		UpdateCustomChromeFrame();
		bHandled = FALSE;
		return 0;
	}

	LRESULT OnDestroy(UINT /*uMsg*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL& bHandled)
	{
		StopTopBarAnimationTimer();
		StopFindPanelAnimationTimer();
		if (m_pCurrentFindReplaceDialog != nullptr && ::IsWindow(m_pCurrentFindReplaceDialog->m_hWnd))
		{
			DetachFindDialogSubclass(m_pCurrentFindReplaceDialog->m_hWnd);
		}
		DetachChromeResizeSubclassesForFindPanelControls();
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
			m_pCurrentFindReplaceDialog = nullptr;
			m_findDialogOriginalProc = nullptr;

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
			m_hMainMenu = ::LoadMenuW(_Module.GetResourceInstance(), MAKEINTRESOURCEW(IDR_MAINFRAME));
			if (m_hMainMenu != nullptr)
			{
				::SetMenu(m_hWnd, m_hMainMenu);
			}
			else
			{
				m_hMainMenu = ::GetMenu(m_hWnd);
			}

			m_hWndClient = m_view.Create(m_hWnd, rcDefault, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | ES_AUTOVSCROLL | ES_MULTILINE | ES_NOHIDESEL, 0);
			AttachChromeResizeSubclass(m_view.m_hWnd);
			m_view.SetLimitText(static_cast<UINT>(LockNote::Core::CryptoService::MaxSupportedPlaintextBytes()));
			m_isWordWrapEnabled = ((::GetWindowLongPtrW(m_view, GWL_STYLE) & WS_HSCROLL) == 0);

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
			UpdateFindPanelVisibility();

			if (!m_text.empty())
			{
				SetViewTextWithoutTracking(m_text);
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
			m_view.SetModify(FALSE);

			// get default UI language, set checkmark in menu
			if (m_nLanguage == 0)
			{
				LANGID langid = GetUserDefaultUILanguage();
				m_nLanguage = langid & 0b0000000111111111;
			}
			if (m_languages.find(static_cast<WORD>(m_nLanguage)) == m_languages.end())
			{
				m_nLanguage = LANG_ENGLISH;
			}
			ApplyPreferredUiLanguage(static_cast<WORD>(m_nLanguage));
			UpdateControlItemTexts();
			CheckLanguage(static_cast<WORD>(m_nLanguage));
			ApplyTheme();
			RefreshToolbarLayout();
			RefreshTopMenuLayout();
			if (::GetMenu(m_hWnd) != nullptr)
			{
				::SetMenu(m_hWnd, nullptr);
			}

			UpdateWindowFrameStyle();
			UpdateCustomChromeFrame();
			SetWindowPos(NULL, 0, 0, m_nWindowSizeX, m_nWindowSizeY, SWP_NOZORDER | SWP_NOMOVE | SWP_FRAMECHANGED);
			CenterWindow();
			LayoutMainControls();

			m_view.SetFocus();

			m_view.SetSel(0, 0);

			RefreshToolbarLayout();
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
		ConfigureEditSearchPlaceholders();
		UpdateThemeMenuChecks();
		ConfigureEncryptionMenu();
		UpdateEncryptionMenuChecks();
		ApplyFindPanelFontsAndTexts();
		UpdateFindPanelButtonsEnabledState();
		RefreshToolbarLayout();
		RefreshTopMenuLayout();
	}

	void ConfigureEditSearchPlaceholders()
	{
		HMENU hMenu = GetMainMenuHandle();
		if (hMenu == nullptr)
		{
			return;
		}

		HMENU hEditMenu = ::GetSubMenu(hMenu, 1);
		if (hEditMenu == nullptr)
		{
			return;
		}

		::RemoveMenu(hEditMenu, kMenuCmdFindPreviousPlaceholder, MF_BYCOMMAND);
		::RemoveMenu(hEditMenu, kMenuCmdReplacePlaceholder, MF_BYCOMMAND);
		::RemoveMenu(hEditMenu, ID_EDIT_FINDPREVIOUS, MF_BYCOMMAND);
		::RemoveMenu(hEditMenu, ID_EDIT_REPLACE_PANEL, MF_BYCOMMAND);

		const int itemCount = ::GetMenuItemCount(hEditMenu);
		int findNextPos = -1;
		for (int pos = 0; pos < itemCount; ++pos)
		{
			if (::GetMenuItemID(hEditMenu, pos) == ID_EDIT_FINDNEXT)
			{
				findNextPos = pos;
				break;
			}
		}
		if (findNextPos < 0)
		{
			return;
		}

		const std::wstring findPrevCaption = GetFindPreviousMenuCaption();
		const std::wstring replaceCaption = GetReplaceMenuCaption();

		::InsertMenuW(
			hEditMenu,
			findNextPos + 1,
			MF_BYPOSITION | MF_STRING,
			ID_EDIT_FINDPREVIOUS,
			findPrevCaption.c_str());
		::InsertMenuW(
			hEditMenu,
			findNextPos + 2,
			MF_BYPOSITION | MF_STRING,
			ID_EDIT_REPLACE_PANEL,
			replaceCaption.c_str());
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

		const UINT themeSystemState = ::GetMenuState(hViewMenu, ID_THEME_SYSTEM, MF_BYCOMMAND);
		if (themeSystemState == static_cast<UINT>(-1))
		{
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
	}

	void ConfigureEncryptionMenu()
	{
		HMENU hMenu = GetMainMenuHandle();
		if (hMenu == nullptr)
		{
			return;
		}

		const std::array<UINT, 4> menuItemsToRemove{
			ID_STEGANOS_PRIVACYSUITE,
			ID_STEGANOS_ONLINESHIELD,
			ID_STEGANOS_LATESTOFFERS,
			ID_STEGANOS_CHECKFORLOCKNOTEUPDATES
		};
		for (const UINT id : menuItemsToRemove)
		{
			RemoveMenu(hMenu, id, MF_BYCOMMAND);
		}

		for (int topIndex = 0; topIndex < GetMenuItemCount(hMenu); ++topIndex)
		{
			HMENU hSubMenu = GetSubMenu(hMenu, topIndex);
			if (hSubMenu == nullptr)
			{
				continue;
			}

			const bool hasEncryptionItems =
				GetMenuState(hSubMenu, ID_STEGANOS_PASSWORD_MANAGER, MF_BYCOMMAND) != static_cast<UINT>(-1) ||
				GetMenuState(hSubMenu, ID_STEGANOS_SAFE, MF_BYCOMMAND) != static_cast<UINT>(-1);
			if (!hasEncryptionItems)
			{
				continue;
			}

			// Reuse the former "Steganos" submenu as a local encryption settings menu.
			MENUITEMINFOW topMenuInfo{ sizeof(topMenuInfo) };
			topMenuInfo.fMask = MIIM_STRING;
			const std::wstring encryptionMenuCaption = GetEncryptionMenuCaption();
			topMenuInfo.dwTypeData = const_cast<LPWSTR>(encryptionMenuCaption.c_str());
			SetMenuItemInfoW(hMenu, topIndex, TRUE, &topMenuInfo);

			for (int pos = GetMenuItemCount(hSubMenu) - 1; pos >= 0; --pos)
			{
				if ((GetMenuState(hSubMenu, pos, MF_BYPOSITION) & MF_SEPARATOR) != 0)
				{
					RemoveMenu(hSubMenu, pos, MF_BYPOSITION);
				}
			}
			break;
		}

		ChangeMenuItemText(ID_STEGANOS_PASSWORD_MANAGER, GetEncryptionModernCaption());
		ChangeMenuItemText(ID_STEGANOS_SAFE, GetEncryptionCompatibilityCaption());
		RefreshToolbarLayout();
		RefreshTopMenuLayout();
		InvalidateTopBar();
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
			ID_STEGANOS_PASSWORD_MANAGER,
			MF_BYCOMMAND | (m_kdfMode == AESLayer::KdfMode::Scrypt ? MF_CHECKED : MF_UNCHECKED));
		menu.CheckMenuItem(
			ID_STEGANOS_SAFE,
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

	LRESULT OnEditCopy(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		m_view.Copy();
		return 0;
	}

	LRESULT OnEditCut(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		m_view.Cut();
		return 0;
	}

	LRESULT OnEditPaste(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		const HWND hFocus = ::GetFocus();
		if (hFocus == m_hFindPanelFindEdit || hFocus == m_hFindPanelReplaceEdit)
		{
			::SendMessageW(hFocus, WM_PASTE, 0, 0);
			return 0;
		}
		if (m_pCurrentFindReplaceDialog &&
			::IsWindow(m_pCurrentFindReplaceDialog->m_hWnd) &&
			::IsWindowVisible(m_pCurrentFindReplaceDialog->m_hWnd))
		{
			m_pCurrentFindReplaceDialog->SendMessageToDescendants(WM_PASTE, 0, 0);
		}
		else
		{
			m_view.Paste();
		}
		return 0;
	}

	LRESULT OnEditUndo(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		if (!m_listUndo.empty())
		{
			::KillTimer(m_hWnd, kUndoTimer);
			m_typing = false;
			m_undoBytes -= m_listUndo.back().m_strText.size();
			m_currentBuffer = std::move(m_listUndo.back());
			m_listUndo.pop_back();
			SetViewTextWithoutTracking(m_currentBuffer.m_strText);
			m_view.SetSel(m_currentBuffer.m_nStartChar, m_currentBuffer.m_nEndChar);
			m_view.SetModify(m_currentBuffer.m_strText != m_text);
			UpdateStatusBar();
		}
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
		UpdateFindPanelButtonsEnabledState();
		UpdateFindPanelMatchStats(std::wstring::npos);
	}

	void UpdateFindPanelMatchStatusLabel()
	{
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

		std::wstring document = utf8_to_wstring(GetText());
		std::wstring lookupDocument = document;
		std::wstring lookupFind = findText;
		if (!(m_dwSearchFlags & FR_MATCHCASE))
		{
			lookupDocument = ToLowerWide(lookupDocument);
			lookupFind = ToLowerWide(lookupFind);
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
		if (visible && m_pCurrentFindReplaceDialog != nullptr && ::IsWindow(m_pCurrentFindReplaceDialog->m_hWnd))
		{
			m_pCurrentFindReplaceDialog->ShowWindow(SW_HIDE);
		}
		if (!visible)
		{
			m_isFindPanelOptionsPopupVisible = false;
			m_isReplacePanelVisible = false;
			UpdatePressedFindPanelButton(nullptr);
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
		if (!visible && IsFindPanelOptionsPopupMessageTarget(m_hPressedFindPanelButton))
		{
			UpdatePressedFindPanelButton(nullptr);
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
		if (!showPopup)
		{
			FocusFindPanelEdit(false);
		}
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

		std::wstring selected(static_cast<size_t>(selEnd - selStart) + 1, L'\0');
		::SendMessageW(m_view, EM_GETSELTEXT, 0, reinterpret_cast<LPARAM>(selected.data()));
		if (!selected.empty() && selected.back() == L'\0')
		{
			selected.pop_back();
		}
		return selected;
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

		std::wstring document = utf8_to_wstring(GetText());
		std::wstring lookupDocument = document;
		std::wstring lookupFind = findText;
		std::wstring lookupReplace = replaceText;
		if (!(m_dwSearchFlags & FR_MATCHCASE))
		{
			lookupDocument = ToLowerWide(lookupDocument);
			lookupFind = ToLowerWide(lookupFind);
			lookupReplace = ToLowerWide(lookupReplace);
		}

		size_t pos = 0;
		size_t replacedCount = 0;
		while (true)
		{
			const size_t hit = lookupDocument.find(lookupFind, pos);
			if (hit == std::wstring::npos)
			{
				break;
			}
			document.replace(hit, findText.size(), replaceText);
			lookupDocument.replace(hit, lookupFind.size(), lookupReplace);
			pos = hit + replaceText.size();
			++replacedCount;
		}

		if (replacedCount > 0)
		{
			FinishTyping();
			m_view.SetSelAll();
			m_view.ReplaceSel(document.c_str(), TRUE);
			m_view.SetSel(0, 0);
			UpdateStatusBar();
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
		if (m_isFindPanelVisible)
		{
			SyncSearchTextFromFindPanel();
		}
		int nBegin = 0;
		int nEnd = 0;
		std::wstring wtext = utf8_to_wstring(GetText());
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
			UpdateStatusBar(false);
			UpdateFindPanelMatchStats(nIndex);
		}
		else
		{
			m_findPanelMatchIndex = 0;
			m_findPanelMatchCount = 0;
			UpdateFindPanelMatchStatusLabel();
			if (!m_isFindPanelVisible)
			{
				char szErrorMessage[MAX_PATH] = "";
				sprintf_s(szErrorMessage, MAX_PATH, STR(IDS_FIND_NOT_FOUND).c_str(), m_strSearchString.c_str());
				Utils::MessageBox(*this, utf8_to_wstring(szErrorMessage).c_str(), MB_OK | MB_ICONWARNING);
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

	LRESULT OnEditSelectAll(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		m_view.SetSelAll();
		return 0;
	}

	LRESULT OnFileExit(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		PostMessage(WM_CLOSE);
		return 0;
	}

	LRESULT OnFindMsgString(UINT, WPARAM, LPARAM lParam, BOOL&)
	{
		CFindReplaceDialog* pDlgFindReplace = CFindReplaceDialog::GetNotifier(lParam);
		ATLASSERT(m_pCurrentFindReplaceDialog == pDlgFindReplace);

		m_dwSearchFlags = (pDlgFindReplace->m_fr.Flags) & (FR_WHOLEWORD|FR_MATCHCASE|FR_DOWN);
		m_strSearchString = wstring_to_utf8(pDlgFindReplace->GetFindString());

		if (pDlgFindReplace->IsTerminating())
		{
			DetachFindDialogSubclass(pDlgFindReplace->m_hWnd);
			m_pCurrentFindReplaceDialog = nullptr;
		}
		else if (pDlgFindReplace->FindNext())
		{
			FindNext();
		}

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
			m_undoBytes += m_currentBuffer.m_strText.size();
			while (!m_listUndo.empty() && (m_undoBytes > kUndoByteBudget || m_listUndo.size() >= kUndoEntryLimit))
			{
				auto& discarded = m_listUndo.front().m_strText;
				m_undoBytes -= discarded.size();
				CryptoPP::SecureWipeBuffer(discarded.data(), discarded.size());
				m_listUndo.pop_front();
			}
			m_listUndo.push_back(std::move(m_currentBuffer));
			m_typing = true;
		}
		m_view.SetModify(TRUE);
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
					Utils::MessageBox(*this, WSTR(IDS_INVALID_PASSWORD), MB_OK | MB_ICONERROR);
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
		UpdateStatusBar(false);
		Utils::MessageBox(*this, WSTR(IDS_PASSWORD_CHANGED), MB_OK | MB_ICONINFORMATION);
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
		m_kdfMode = (wID == ID_STEGANOS_SAFE)
			? AESLayer::KdfMode::Pbkdf2Sha256
			: AESLayer::KdfMode::Scrypt;

		if (m_kdfMode != oldMode)
		{
			m_kdfChanged = true;
			UpdateStatusBar(false);
			m_bTraitsChanged = true;
		}
		UpdateEncryptionMenuChecks();
		return 0;
	}
};

