// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#pragma once

#include "../Helper/WinRTBaseWrapper.h"
#include <wil/resource.h>
#include <functional>
#include <optional>
#include <string>

class DarkModeManager;
class ResourceLoader;

// A custom info tip window, shown when the mouse hovers over an item in the listview. This
// replaces the standard listview info tip, which doesn't support interactive content.
//
// The window contains a toolbar row (with a set of copy buttons) at the top, along with the info
// tip text underneath. The window is shown when the mouse hovers over an item and hidden when the
// mouse leaves it (or one of the buttons is clicked).
class InfoTipPopup
{
public:
	using CopyItemCallback = std::function<void()>;

	InfoTipPopup(HWND ownerWindow, const ResourceLoader *resourceLoader,
		DarkModeManager *darkModeManager);
	~InfoTipPopup();

	HWND GetHWND() const;

	void SetCopyNameCallback(CopyItemCallback callback);
	void SetCopyPathCallback(CopyItemCallback callback);

	// Shows the popup at the specified position (in screen coordinates), with the specified
	// initial text. The text is the item name; it's typically replaced by the full info tip text
	// once that's available.
	void Show(const POINT &pointScreen, const std::wstring &text);
	void Hide();
	void SetText(const std::wstring &text);
	bool IsVisible() const;

private:
	static constexpr wchar_t WINDOW_CLASS_NAME[] = L"Explorer++InfoTipPopup";

	static constexpr int BORDER_SIZE = 1;
	static constexpr int TEXT_PADDING = 5;
	static constexpr int TOOLBAR_ROW_PADDING = 4;
	static constexpr int BUTTON_PADDING = 5;
	static constexpr int BUTTON_GAP = 2;
	static constexpr int MAX_WIDTH_96DPI = 360;
	static constexpr int ICON_SIZE_96DPI = 16;

	static bool RegisterWindowClass(HINSTANCE instance);
	static LRESULT CALLBACK WndProcStub(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

	LRESULT WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
	void OnPaint(HDC hdc);
	void DrawTextSection(HDC hdc, const RECT &clientRect);
	void DrawButton(HDC hdc, int buttonIndex);
	void CreateButtonTooltips();
	void AddButtonTooltip(int buttonIndex, const std::wstring &tooltipText);
	void UpdateButtonTooltipRects();
	void OnMouseMove();
	void OnMouseLeave();
	void OnLButtonDown();
	void OnLButtonUp();
	void UpdateLayout();
	POINT GetCursorClientPosition() const;
	std::optional<int> GetButtonAtPoint(const POINT &point) const;
	RECT GetButtonRect(int buttonIndex) const;
	COLORREF GetBackgroundColor() const;
	COLORREF GetBorderColor() const;
	COLORREF GetTextColor() const;
	COLORREF GetButtonHotColor() const;
	COLORREF GetButtonPressedColor() const;
	void LoadIcons();
	void UpdateDpi();

	HWND m_hwnd = nullptr;
	HWND m_ownerWindow = nullptr;
	const ResourceLoader *m_resourceLoader;
	DarkModeManager *m_darkModeManager;

	CopyItemCallback m_copyNameCallback;
	CopyItemCallback m_copyPathCallback;

	std::wstring m_text;
	wil::unique_hfont m_font;
	wil::unique_hicon m_copyNameIcon;
	wil::unique_hicon m_copyPathIcon;
	wil::unique_hwnd m_tooltip;
	std::wstring m_copyNameTooltipText;
	std::wstring m_copyPathTooltipText;
	int m_iconSize = 0;
	int m_toolbarRowHeight = 0;
	int m_buttonWidth = 0;
	std::optional<int> m_hotButton;
	std::optional<int> m_pressedButton;
	bool m_trackingMouseLeave = false;
	int m_dpi = 96;
};
