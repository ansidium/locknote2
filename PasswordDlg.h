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

#include <atomic>
#include <thread>
#include "utils.h"
#include "NoteUpgrade.h"
#include "DialogStyle.h"

class CPasswordDlg : public CDialogImpl<CPasswordDlg>
{
public:
	enum { IDD = IDD_PASSWORD };

	struct UpgradeRequest
	{
		std::wstring path;
		std::optional<Utils::FileVersion> expected, source;
		bool keepBackup{};
		LockNote::Upgrade::Result result{ LockNote::Upgrade::Result::Failed };
	};

	CPasswordDlg(UpgradeRequest& request, bool dark)
		: m_dual(false), m_dark(dark), m_upgrade(&request) {}

	explicit CPasswordDlg(bool dualInput, std::optional<bool> dark)
		: m_dual(dualInput), m_dark(dark) {}

	std::string TakePassword() { return std::move(m_password); }

	BEGIN_MSG_MAP(CPasswordDlg)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_DPICHANGED, OnDpiChanged)
		MESSAGE_HANDLER(WM_ACTIVATE, OnActivate)
		MESSAGE_HANDLER(WM_TIMER, OnUpgradeTimer)
		MESSAGE_HANDLER(WM_CTLCOLORBTN, OnColor)
		MESSAGE_HANDLER(WM_PAINT, OnPaint)
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnFrameClick)
		MESSAGE_HANDLER(WM_CTLCOLORDLG, OnColor)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnColor)
		MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnColor)
		MESSAGE_HANDLER(WM_DRAWITEM, OnDrawItem)
		COMMAND_HANDLER(IDC_PASSWORD1, EN_CHANGE, OnTextChanged)
		COMMAND_HANDLER(IDC_PASSWORD2, EN_CHANGE, OnTextChanged)
		COMMAND_HANDLER(IDC_PASSWORD1, EN_SETFOCUS, OnFocus)
		COMMAND_HANDLER(IDC_PASSWORD1, EN_KILLFOCUS, OnFocus)
		COMMAND_HANDLER(IDC_PASSWORD2, EN_SETFOCUS, OnFocus)
		COMMAND_HANDLER(IDC_PASSWORD2, EN_KILLFOCUS, OnFocus)
		COMMAND_ID_HANDLER(IDC_PASSWORD_SHOW, OnReveal)
		COMMAND_ID_HANDLER(IDC_PASSWORD_SHOW2, OnReveal)
		COMMAND_ID_HANDLER(IDOK, OnCloseCmd)
		COMMAND_ID_HANDLER(IDCANCEL, OnCloseCmd)
	END_MSG_MAP()

private:
	DialogStyle m_style;
	const bool m_dual;
	const std::optional<bool> m_dark;
	std::string m_password;
	std::wstring m_prompt;
	UINT m_status{};
	size_t m_statusIndex{};
	std::array<RECT, 2> m_feedback{};
	static constexpr std::array<int, 2> kEdit{ IDC_PASSWORD1, IDC_PASSWORD2 };
	static constexpr std::array<int, 2> kLabel{ IDC_STATIC_PASSWORD1, IDC_STATIC_PASSWORD2 };
	static constexpr std::array<int, 2> kReveal{ IDC_PASSWORD_SHOW, IDC_PASSWORD_SHOW2 };
	std::array<bool, 2> m_visible{};
	std::array<RECT, 2> m_frames{};
	UpgradeRequest* m_upgrade{};
	static constexpr UINT_PTR kUpgradeTimer = 1;
	std::atomic<bool> m_finished{};
	std::jthread m_worker; // Join before releasing the dialog's password or the caller's request.

	bool UseDarkTheme() const
	{
		if (m_dark)
			return *m_dark;
		int theme = 0;
		std::string stored;
		if (Utils::LoadResource("THEMEMODE", "INFORMATION", stored) &&
			Utils::TryParseInt(stored, theme) && (theme == 1 || theme == 2))
			return theme == 2;

		DWORD light = 1, bytes = sizeof(light);
		return ::RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
			L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &bytes) == ERROR_SUCCESS && !light;
	}

	void AddControl(LPCWSTR type, int id, DWORD style, LPCWSTR caption)
	{
		::CreateWindowExW(0, type, caption, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, m_hWnd,
			reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)), _Module.GetModuleInstance(), nullptr);
	}

	void CheckCapsLock()
	{
		const bool show = !m_worker.joinable() && (!m_status || m_statusIndex != 0) && (::GetKeyState(VK_CAPITAL) & 1);
		GetDlgItem(IDC_PASSWORD_CAPS).ShowWindow(show ? SW_SHOWNA : SW_HIDE);
	}

	static LRESULT CALLBACK EditProc(HWND edit, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR id, DWORD_PTR data)
	{
		if (msg == WM_KEYUP && wParam == VK_CAPITAL)
			reinterpret_cast<CPasswordDlg*>(data)->CheckCapsLock();
		else if (msg == WM_NCDESTROY)
			::RemoveWindowSubclass(edit, EditProc, id);
		return ::DefSubclassProc(edit, msg, wParam, lParam);
	}

	LRESULT OnInitDialog(UINT, WPARAM, LPARAM, BOOL&)
	{
		SetWindowTextW(WSTR(IDR_MAINFRAME).c_str());
		ModifyStyle(0, WS_CLIPCHILDREN);
		const bool changing = !m_dual && ::GetWindow(m_hWnd, GW_OWNER) != nullptr;
		const UINT prompt = m_upgrade ? IDS_UPGRADE_TITLE : m_dual ? IDS_ENTER_NEW_PASSWORD :
			changing ? IDS_CURRENT_PASSWORD : IDS_ENTER_PASSWORD;
		const UINT action = m_upgrade ? IDS_UPGRADE_ACTION : m_dual ? IDS_PASSWORD_CREATE_ACTION :
			changing ? IDS_PASSWORD_CONTINUE_ACTION : IDS_PASSWORD_OPEN_ACTION;
		m_prompt = WSTR(prompt);
		SetDlgItemText(IDOK, WSTR(action).c_str());
		SetDlgItemText(IDC_INFOTEXT, m_prompt.c_str());
		SetDlgItemText(IDC_STATIC_PASSWORD1, WSTR(m_upgrade ? IDS_CURRENT_PASSWORD : IDS_PASSWORD).c_str());
		SetDlgItemText(IDC_STATIC_PASSWORD2, WSTR(IDS_PASSWORD_REPEAT).c_str());
		SetDlgItemText(IDCANCEL, WSTR(IDS_CANCEL).c_str());
		if (HWND group = GetDlgItem(IDC_STATIC))
			::ShowWindow(group, SW_HIDE);
		if (!m_dual)
		{
			GetDlgItem(IDC_PASSWORD2).ShowWindow(SW_HIDE);
			GetDlgItem(IDC_STATIC_PASSWORD2).ShowWindow(SW_HIDE);
		}
		AddControl(L"Static", IDC_PASSWORD_STATUS, SS_RIGHT | SS_NOPREFIX, L"");
		AddControl(L"Static", IDC_PASSWORD_CAPS, SS_RIGHT | SS_NOPREFIX, WSTR(IDS_PASSWORD_CAPS_LOCK).c_str());
		for (size_t i = 0; i < (m_dual ? 2u : 1u); ++i)
		{
			auto edit = GetDlgItem(kEdit[i]);
			GetDlgItem(kLabel[i]).ModifyStyleEx(WS_EX_RIGHT, 0);
			GetDlgItem(kLabel[i]).ModifyStyle(SS_TYPEMASK, SS_LEFT);
			edit.ModifyStyle(WS_BORDER, 0);
			edit.ModifyStyleEx(WS_EX_CLIENTEDGE | WS_EX_STATICEDGE | WS_EX_WINDOWEDGE, 0, SWP_FRAMECHANGED);
			::SetWindowSubclass(edit, EditProc, 0, reinterpret_cast<DWORD_PTR>(this));
			AddControl(L"Button", kReveal[i], WS_TABSTOP | BS_OWNERDRAW, WSTR(IDS_PASSWORD_SHOW).c_str());
			auto reveal = GetDlgItem(kReveal[i]);
			DialogStyle::PrepareButton(reveal, edit);
			// Keep the accessible label, edit and reveal command together in tab order.
			GetDlgItem(kLabel[i]).SetWindowPos(i ? GetDlgItem(kReveal[0]).m_hWnd : HWND_TOP, 0, 0, 0, 0,
				SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
			edit.SetWindowPos(GetDlgItem(kLabel[i]), 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
			reveal.SetWindowPos(edit, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
			SetVisible(i, false);
		}
		DialogStyle::PrepareButton(GetDlgItem(IDOK));
		DialogStyle::PrepareButton(GetDlgItem(IDCANCEL));
		const bool dark = UseDarkTheme();
		if (m_upgrade)
		{
			AddControl(L"Static", IDC_UPGRADE_TARGET, SS_PATHELLIPSIS | SS_NOPREFIX, m_upgrade->path.c_str());
			AddControl(L"Static", IDC_UPGRADE_INFO, SS_LEFT | SS_NOPREFIX, WSTR(IDS_UPGRADE_INFO).c_str());
			AddControl(L"Button", IDC_UPGRADE_BACKUP, WS_TABSTOP | BS_AUTOCHECKBOX, WSTR(IDS_UPGRADE_BACKUP).c_str());
			auto backup = GetDlgItem(IDC_UPGRADE_BACKUP);
			if (!backup || !GetDlgItem(IDC_UPGRADE_TARGET) || !GetDlgItem(IDC_UPGRADE_INFO))
			{
				EndDialog(IDCANCEL);
				return FALSE;
			}
			backup.SetWindowPos(GetDlgItem(IDC_PASSWORD_SHOW), 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
			DialogStyle::ApplyExplorerTheme(backup, dark);
		}
		m_style.Initialize(*this, dark);
		Layout();
		CenterWindow(GetParent());
		GetDlgItem(IDC_PASSWORD1).SetFocus();
		return FALSE;
	}

	void ShowFeedback()
	{
		const auto& box = m_feedback[m_statusIndex];
		DialogStyle::Place(GetDlgItem(IDC_PASSWORD_STATUS), box.left, box.top, box.right - box.left, box.bottom - box.top);
		GetDlgItem(IDC_PASSWORD_STATUS).ShowWindow(m_status ? SW_SHOWNA : SW_HIDE);
		CheckCapsLock();
	}

	void Layout(const RECT* suggested = nullptr)
	{
		const auto px = [this](int value) { return m_style.Px(value); };
		const auto measure = [this](UINT id) { return DialogStyle::Measure(*this, m_style.body, WSTR(id)); };
		const auto label = measure(m_upgrade ? IDS_CURRENT_PASSWORD : IDS_PASSWORD);
		const int labelHeight = label.cy;
		const int margin = px(24), gap = px(12);
		const int emptyWidth = measure(IDS_PASSWORD_EMPTY).cx;
		const int capsWidth = measure(IDS_PASSWORD_CAPS_LOCK).cx;
		int content = (std::max)(px(352), static_cast<int>(label.cx) + gap + (std::max)(capsWidth, emptyWidth));
		if (m_dual)
		{
			const int feedbackWidth = (std::max)({ emptyWidth, static_cast<int>(measure(IDS_PASSWORD_MISMATCH).cx),
				static_cast<int>(measure(IDS_PASSWORD_READY).cx) });
			content = (std::max)(content, static_cast<int>(measure(IDS_PASSWORD_REPEAT).cx) + gap + feedbackWidth);
		}
		if (m_upgrade)
		{
			content = (std::max)({ content, px(416), static_cast<int>(measure(IDS_UPGRADE_BACKUP).cx) + px(32),
				static_cast<int>(label.cx + measure(IDS_INVALID_PASSWORD).cx) + gap });
		}
		const int width = content + 2 * margin;
		const int promptHeight = DialogStyle::TextHeight(*this, m_style.heading, m_prompt, content);
		GetDlgItem(IDC_INFOTEXT).SetFont(m_style.heading, FALSE);
		DialogStyle::Place(GetDlgItem(IDC_INFOTEXT), margin, px(16), content, promptHeight);
		int y = px(16) + promptHeight;
		if (m_upgrade)
		{
			y += px(8);
			GetDlgItem(IDC_UPGRADE_TARGET).SetFont(m_style.action, FALSE);
			DialogStyle::Place(GetDlgItem(IDC_UPGRADE_TARGET), margin, y, content, labelHeight + px(2));
			y += labelHeight + px(8);
			const int infoHeight = DialogStyle::TextHeight(*this, m_style.body, WSTR(IDS_UPGRADE_INFO), content);
			DialogStyle::Place(GetDlgItem(IDC_UPGRADE_INFO), margin, y, content, infoHeight);
			y += infoHeight;
		}
		y += px(18);
		DialogStyle::Place(GetDlgItem(IDC_PASSWORD_CAPS), margin + content - capsWidth, y, capsWidth, labelHeight);
		for (size_t i = 0; i < (m_dual ? 2u : 1u); ++i)
		{
			const int labelWidth = i ? measure(IDS_PASSWORD_REPEAT).cx : label.cx;
			DialogStyle::Place(GetDlgItem(kLabel[i]), margin, y, labelWidth + px(2), labelHeight);
			m_feedback[i] = { margin + labelWidth + gap, y, margin + content, y + labelHeight };
			y += labelHeight + px(6);
			const int height = px(40), target = px(32);
			const int revealX = margin + content - target - (height - target) / 2;
			m_frames[i] = { margin, y, margin + content, y + height };
			// A borderless single-line EDIT top-aligns its caret. Centre the actual font line.
			const int x = margin + px(4);
			DialogStyle::Place(GetDlgItem(kEdit[i]), x, y + (height - labelHeight) / 2, revealX - x, labelHeight);
			SendDlgItemMessage(kEdit[i], EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(px(8), px(4)));
			DialogStyle::Place(GetDlgItem(kReveal[i]), revealX, y + (height - target) / 2, target, target);
			y += height + px(m_upgrade ? 12 : m_dual && i == 0 ? 14 : 20);
		}
		if (m_upgrade)
		{
			const int checkHeight = (std::max)(labelHeight + px(4), px(24));
			DialogStyle::Place(GetDlgItem(IDC_UPGRADE_BACKUP), margin, y, content, checkHeight);
			y += checkHeight + px(16);
		}
		ShowFeedback();
		const int buttonWidth = (content - px(8)) / 2;
		DialogStyle::Place(GetDlgItem(IDOK), margin, y, buttonWidth, px(36));
		DialogStyle::Place(GetDlgItem(IDCANCEL), width - margin - buttonWidth, y, buttonWidth, px(36));
		DialogStyle::Resize(*this, width, y + px(36) + px(20), suggested);
	}

	LRESULT OnFrameClick(UINT, WPARAM wParam, LPARAM lParam, BOOL& handled)
	{
		if (m_worker.joinable()) return 0;
		POINT pt{ static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
		for (size_t i = 0; i < m_frames.size(); ++i)
		{
			if (!::PtInRect(&m_frames[i], pt)) continue;
			auto edit = GetDlgItem(kEdit[i]);
			::MapWindowPoints(m_hWnd, edit, &pt, 1);
			RECT bounds{};
			edit.GetClientRect(&bounds);
			return edit.SendMessage(WM_LBUTTONDOWN, wParam, MAKELPARAM(pt.x, bounds.bottom / 2));
		}
		handled = FALSE;
		return 0;
	}

	LRESULT OnDpiChanged(UINT, WPARAM wParam, LPARAM lParam, BOOL&)
	{
		m_style.SetDpi(*this, HIWORD(wParam));
		Layout(reinterpret_cast<const RECT*>(lParam));
		Invalidate();
		return TRUE;
	}

	void SetVisible(size_t index, bool visible)
	{
		m_visible[index] = visible;
		SendDlgItemMessage(kEdit[index], EM_SETPASSWORDCHAR, visible ? 0 : L'\x25cf');
		SetDlgItemText(kReveal[index], WSTR(visible ? IDS_PASSWORD_HIDE : IDS_PASSWORD_SHOW).c_str());
		GetDlgItem(kEdit[index]).Invalidate();
		GetDlgItem(kReveal[index]).Invalidate();
	}

	LRESULT OnActivate(UINT, WPARAM wParam, LPARAM, BOOL& handled)
	{
		if (LOWORD(wParam) == WA_INACTIVE)
		{
			for (size_t i = 0; i < m_visible.size(); ++i)
				if (m_visible[i])
					SetVisible(i, false);
		}
		else
			CheckCapsLock();
		RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
		handled = FALSE;
		return 0;
	}

	LRESULT OnReveal(WORD, WORD id, HWND, BOOL&)
	{
		if (m_worker.joinable()) return 0;
		const size_t index = id == IDC_PASSWORD_SHOW2 ? 1 : 0;
		SetVisible(index, !m_visible[index]);
		return 0;
	}

	void SetStatus(UINT id, size_t index = 0)
	{
		if (m_status == id && m_statusIndex == index) return;
		m_status = id;
		m_statusIndex = index;
		SetDlgItemText(IDC_PASSWORD_STATUS, id ? WSTR(id).c_str() : L"");
		ShowFeedback();
		for (const RECT& frame : m_frames)
			InvalidateRect(&frame, FALSE);
	}

	bool Validate(bool submit)
	{
		const int first = GetDlgItem(IDC_PASSWORD1).GetWindowTextLength();
		const int second = GetDlgItem(IDC_PASSWORD2).GetWindowTextLength();
		if (!first || (m_dual && !second))
		{
			SetStatus(submit ? IDS_PASSWORD_EMPTY : 0, first ? 1 : 0);
			if (submit)
				GetDlgItem(first ? IDC_PASSWORD2 : IDC_PASSWORD1).SetFocus();
			return false;
		}
		if (!m_dual && !submit)
		{
			SetStatus(0);
			return true;
		}
		if (m_dual && first != second)
		{
			// A shorter confirmation is usually still being typed.
			SetStatus(submit || second > first ? IDS_PASSWORD_MISMATCH : 0, 1);
			if (submit)
				GetDlgItem(IDC_PASSWORD2).SetFocus();
			return false;
		}

		// Avoid converting or retaining a second password. Wipe both temporary buffers.
		CryptoPP::SecBlock<wchar_t> a(static_cast<size_t>(first) + 1), b(m_dual ? a.size() : 0);
		const UINT read = GetDlgItemText(IDC_PASSWORD1, a.data(), first + 1);
		bool valid = read == static_cast<UINT>(first);
		if (m_dual)
		{
			valid = valid && GetDlgItemText(IDC_PASSWORD2, b.data(), second + 1) == static_cast<UINT>(second) &&
				CryptoPP::VerifyBufsEqual(reinterpret_cast<const CryptoPP::byte*>(a.data()),
					reinterpret_cast<const CryptoPP::byte*>(b.data()), static_cast<size_t>(first) * sizeof(wchar_t));
		}
		if (valid && submit)
			m_password = wchar_to_utf8(a.data());
		if (m_dual)
			SetStatus(valid ? IDS_PASSWORD_READY : IDS_PASSWORD_MISMATCH, 1);
		if (!valid && submit)
			GetDlgItem(m_dual ? IDC_PASSWORD2 : IDC_PASSWORD1).SetFocus();
		return valid;
	}

	void SetUpgradeBusy(bool busy)
	{
		for (int id : { IDC_PASSWORD1, IDC_PASSWORD_SHOW, IDC_UPGRADE_BACKUP, IDOK, IDCANCEL })
			GetDlgItem(id).EnableWindow(!busy);
		::EnableMenuItem(::GetSystemMenu(m_hWnd, FALSE), SC_CLOSE, MF_BYCOMMAND | (busy ? MF_GRAYED : MF_ENABLED));
		SetDlgItemText(IDOK, WSTR(busy ? IDS_UPGRADE_PROGRESS : IDS_UPGRADE_ACTION).c_str());
		CheckCapsLock();
	}

	void StartUpgrade()
	{
		m_upgrade->keepBackup = IsDlgButtonChecked(IDC_UPGRADE_BACKUP) == BST_CHECKED;
		SetVisible(0, false);
		SetDlgItemText(IDC_PASSWORD1, L"");
		m_finished = false;
		// Keep the modal dialog responsive. Only the worker touches the password until it finishes.
		if (::SetTimer(m_hWnd, kUpgradeTimer, 50, nullptr))
		{
			try
			{
				m_worker = std::jthread([this] {
					try
					{
						m_upgrade->result = LockNote::Upgrade::Apply(m_upgrade->path, m_password,
							m_upgrade->expected, m_upgrade->source, m_upgrade->keepBackup);
					}
					catch (...) { m_upgrade->result = LockNote::Upgrade::Result::CheckFiles; }
					CryptoPP::SecureWipeBuffer(m_password.data(), m_password.size());
					m_password.clear();
					m_finished = true;
				});
			}
			catch (...) { ::KillTimer(m_hWnd, kUpgradeTimer); }
			if (m_worker.joinable())
			{
				SetUpgradeBusy(true);
				return;
			}
		}
		CryptoPP::SecureWipeBuffer(m_password.data(), m_password.size());
		m_password.clear();
		m_upgrade->result = LockNote::Upgrade::Result::Failed;
		EndDialog(IDOK);
	}

	LRESULT OnUpgradeTimer(UINT, WPARAM timer, LPARAM, BOOL& handled)
	{
		handled = timer == kUpgradeTimer && m_worker.joinable();
		if (!handled || !m_finished.load()) return 0;
		::KillTimer(m_hWnd, kUpgradeTimer);
		m_worker.join();
		if (m_upgrade->result == LockNote::Upgrade::Result::WrongPassword)
		{
			SetUpgradeBusy(false);
			SetStatus(IDS_INVALID_PASSWORD);
			GetDlgItem(IDC_PASSWORD1).SetFocus();
		}
		else EndDialog(IDOK);
		return 0;
	}

	LRESULT OnCloseCmd(WORD, WORD id, HWND, BOOL&)
	{
		if (m_worker.joinable()) return 0;
		if (id == IDCANCEL) EndDialog(id);
		else if (Validate(true))
		{
			if (m_upgrade) StartUpgrade();
			else EndDialog(id);
		}
		return 0;
	}

	LRESULT OnTextChanged(WORD, WORD, HWND, BOOL&)
	{
		Validate(false);
		return 0;
	}

	LRESULT OnFocus(WORD code, WORD id, HWND, BOOL&)
	{
		if (code == EN_SETFOCUS) CheckCapsLock();
		InvalidateRect(&m_frames[id == IDC_PASSWORD1 ? 0 : 1], FALSE);
		return 0;
	}

	LRESULT OnColor(UINT message, WPARAM wParam, LPARAM lParam, BOOL&)
	{
		const auto dc = reinterpret_cast<HDC>(wParam);
		const auto control = reinterpret_cast<HWND>(lParam);
		if (message == WM_CTLCOLOREDIT || (message == WM_CTLCOLORSTATIC && control == GetDlgItem(IDC_PASSWORD1)))
		{
			::SetTextColor(dc, m_style.foreground);
			::SetBkColor(dc, m_style.input);
			return reinterpret_cast<LRESULT>(m_style.field.m_hBrush);
		}
		if (message == WM_CTLCOLORSTATIC || message == WM_CTLCOLORBTN)
		{
			COLORREF color = m_style.foreground;
			if (control == GetDlgItem(IDC_PASSWORD_STATUS))
				color = m_status == IDS_PASSWORD_READY ? m_style.success : m_style.error;
			else if (control == GetDlgItem(IDC_PASSWORD_CAPS))
				color = m_style.warning;
			else if (m_upgrade && control == GetDlgItem(IDC_UPGRADE_INFO))
				color = m_style.muted;
			::SetTextColor(dc, color);
			::SetBkColor(dc, m_style.surface);
		}
		return reinterpret_cast<LRESULT>(m_style.background.m_hBrush);
	}

	LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL&)
	{
		CPaintDC dc(*this);
		RECT client{};
		GetClientRect(&client);
		::FillRect(dc, &client, m_style.background);
		for (size_t i = 0; i < (m_dual ? 2u : 1u); ++i)
		{
			const bool focus = ::GetFocus() == GetDlgItem(kEdit[i]);
			const bool invalid = m_status && m_status != IDS_PASSWORD_READY && i == m_statusIndex;
			DialogStyle::DrawField(dc, m_frames[i], m_style.input, m_style.border,
				invalid ? m_style.error : m_style.accent, m_style.surface, focus || invalid, m_style.dpi);
		}
		return 0;
	}

	LRESULT OnDrawItem(UINT, WPARAM, LPARAM lParam, BOOL& handled)
	{
		const auto& item = *reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
		if (item.CtlType != ODT_BUTTON)
		{
			handled = FALSE;
			return 0;
		}
		const bool reveal = item.CtlID == IDC_PASSWORD_SHOW || item.CtlID == IDC_PASSWORD_SHOW2;
		const bool visible = reveal && m_visible[item.CtlID == IDC_PASSWORD_SHOW2 ? 1 : 0];
		m_style.DrawButton(item, reveal, visible);
		return TRUE;
	}
};

inline std::string PromptForPassword(HWND owner, bool dual, std::optional<bool> dark = std::nullopt)
{
	CPasswordDlg dialog(dual, dark);
	return dialog.DoModal(owner) == IDOK ? dialog.TakePassword() : std::string{};
}

std::string GetPasswordDlg(HWND owner) { return PromptForPassword(owner, false); }
std::string GetPasswordDlg(HWND owner, bool dark) { return PromptForPassword(owner, false, dark); }
std::string GetNewPasswordDlg(HWND owner) { return PromptForPassword(owner, true); }
std::string GetNewPasswordDlg(HWND owner, bool dark) { return PromptForPassword(owner, true, dark); }
