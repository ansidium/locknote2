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

#include <shellapi.h>
#include "utils.h"
#include "DialogStyle.h"

class CAboutDlg : public CDialogImpl<CAboutDlg>
{
public:
	enum { IDD = IDD_ABOUTBOX };

	void SetUseDarkTheme(bool dark) { m_dark = dark; }

	BEGIN_MSG_MAP(CAboutDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_DPICHANGED, OnDpiChanged)
		MESSAGE_HANDLER(WM_CTLCOLORDLG, OnColor)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColor)
		MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
		COMMAND_ID_HANDLER(IDC_VISIT_WEBSITE, OnVisitWebsite)
		COMMAND_ID_HANDLER(IDOK, OnCloseCmd)
		COMMAND_ID_HANDLER(IDCANCEL, OnCloseCmd)
	END_MSG_MAP()

private:
	DialogStyle m_style;
	bool m_dark{};
	CWindow m_title, m_fork, m_icon;

	LRESULT OnInitDialog(UINT, WPARAM, LPARAM, BOOL&)
	{
		SetWindowTextW(WSTR(IDS_ABOUT_TITLE).c_str());
		const auto copyright = WSTR(IDS_COPYRIGHT);
		const auto split = copyright.find(L"\r\n");
		const auto title = copyright.substr(0, split);
		SetDlgItemText(IDC_COPYRIGHT, split == std::wstring::npos ? copyright.c_str() : copyright.c_str() + split + 2);
		GetDlgItem(IDC_COPYRIGHT).ModifyStyleEx(WS_EX_CLIENTEDGE, 0, SWP_FRAMECHANGED);
		GetDlgItem(IDC_COPYRIGHT).ModifyStyle(WS_BORDER, WS_TABSTOP, SWP_FRAMECHANGED);
		SetDlgItemText(IDC_VISIT_WEBSITE, WSTR(IDS_VISIT_WEBSITE).c_str());
		DialogStyle::PrepareButton(GetDlgItem(IDC_VISIT_WEBSITE));
		DialogStyle::PrepareButton(GetDlgItem(IDOK));

		const auto label = [this](LPCWSTR text, DWORD style) {
			return ::CreateWindowExW(0, L"Static", text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0,
				m_hWnd, nullptr, _Module.GetModuleInstance(), nullptr);
		};
		m_icon = label(nullptr, SS_ICON | SS_CENTERIMAGE);
		m_title = label(title.c_str(), SS_LEFT | SS_NOPREFIX);
		m_fork = label(WSTR(IDS_ABOUT_FORK).c_str(), SS_LEFT | SS_NOPREFIX);
		m_style.Initialize(*this, m_dark);
		Layout();
		CenterWindow(GetParent());
		return TRUE;
	}

	void Layout(const RECT* suggested = nullptr)
	{
		const auto px = [this](int value) { return m_style.Px(value); };
		const int width = px(484), margin = px(24), content = width - 2 * margin;
		const int iconSize = px(42), headingX = margin + iconSize + px(14);
		const int headingWidth = width - margin - headingX;
		const int subtitleHeight = DialogStyle::TextHeight(*this, m_style.body, WSTR(IDS_ABOUT_FORK), headingWidth);
		m_title.SetFont(m_style.heading, FALSE);
		const auto icon = ::LoadImageW(_Module.GetResourceInstance(), MAKEINTRESOURCEW(IDR_MAINFRAME),
			IMAGE_ICON, iconSize, iconSize, LR_SHARED);
		m_icon.SendMessage(STM_SETICON, reinterpret_cast<WPARAM>(icon));
		DialogStyle::Place(m_icon, margin, margin, iconSize, iconSize);
		DialogStyle::Place(m_title, headingX, margin, headingWidth, px(26));
		DialogStyle::Place(m_fork, headingX, margin + px(26), headingWidth, subtitleHeight);
		int y = margin + (std::max)(iconSize, px(26) + subtitleHeight) + px(20);
		DialogStyle::Place(GetDlgItem(IDC_COPYRIGHT), margin, y, content, px(178));
		y += px(178) + px(20);
		DialogStyle::Place(GetDlgItem(IDC_VISIT_WEBSITE), margin, y, content - px(136), px(36));
		DialogStyle::Place(GetDlgItem(IDOK), width - margin - px(124), y, px(124), px(36));
		DialogStyle::Resize(*this, width, y + px(36) + margin, suggested);
	}

	LRESULT OnDpiChanged(UINT, WPARAM wParam, LPARAM lParam, BOOL&)
	{
		m_style.SetDpi(*this, HIWORD(wParam));
		Layout(reinterpret_cast<const RECT*>(lParam));
		Invalidate();
		return TRUE;
	}

	LRESULT OnColor(UINT message, WPARAM wParam, LPARAM lParam, BOOL&)
	{
		if (message == WM_CTLCOLORSTATIC)
		{
			const auto dc = reinterpret_cast<HDC>(wParam);
			::SetTextColor(dc, reinterpret_cast<HWND>(lParam) == m_fork ? m_style.muted : m_style.foreground);
			::SetBkColor(dc, m_style.surface);
		}
		return reinterpret_cast<LRESULT>(m_style.background.m_hBrush);
	}

	LRESULT OnDrawItem(UINT, WPARAM, LPARAM lParam, BOOL& handled)
	{
		const auto& item = *reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
		if (item.CtlType != ODT_BUTTON)
		{
			handled = FALSE;
			return 0;
		}
		m_style.DrawButton(item);
		return TRUE;
	}

	LRESULT OnVisitWebsite(WORD /*wNotifyCode*/, WORD /*wID*/, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		const HINSTANCE result = ::ShellExecuteW(
			*this,
			L"open",
			L"https://www.steganos.com/en/products/steganos-locknote-2",
			nullptr,
			nullptr,
			SW_SHOWNORMAL);
		if (reinterpret_cast<INT_PTR>(result) <= 32)
		{
			Utils::MessageBox(*this, L"Unable to open the LockNote website.", MB_OK | MB_ICONERROR);
		}
		return 0;
	}

	LRESULT OnCloseCmd(WORD /*wNotifyCode*/, WORD wID, HWND /*hWndCtl*/, BOOL& /*bHandled*/)
	{
		EndDialog(wID);
		return 0;
	}
};
