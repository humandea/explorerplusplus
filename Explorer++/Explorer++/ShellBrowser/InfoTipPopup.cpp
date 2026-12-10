// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#include "stdafx.h"
#include "InfoTipPopup.h"
#include "DarkModeManager.h"
#include "Icon.h"
#include "MainResource.h"
#include "ResourceLoader.h"
#include "../Helper/Controls.h"
#include "../Helper/DpiCompatibility.h"
#include "../Helper/ImageInterop.h"
#include <algorithm>

namespace
{

constexpr int COPY_NAME_BUTTON_INDEX = 0;
constexpr int COPY_PATH_BUTTON_INDEX = 1;
constexpr int NUM_BUTTONS = 2;

}

InfoTipPopup::InfoTipPopup(HWND ownerWindow, const ResourceLoader *resourceLoader,
	DarkModeManager *darkModeManager) :
	m_ownerWindow(ownerWindow),
	m_resourceLoader(resourceLoader),
	m_darkModeManager(darkModeManager)
{
	auto instance = GetModuleHandle(nullptr);

	static bool windowClassRegistered = false;

	if (!windowClassRegistered)
	{
		CHECK(RegisterWindowClass(instance));
		windowClassRegistered = true;
	}

	UpdateDpi();

	m_hwnd = CreateWindowEx(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE, WINDOW_CLASS_NAME,
		nullptr, WS_POPUP, 0, 0, 0, 0, m_ownerWindow, nullptr, instance, this);
	CHECK(m_hwnd);

	m_copyNameTooltipText = m_resourceLoader->LoadString(IDS_INFO_TIP_COPY_ITEM_NAME);
	m_copyPathTooltipText = m_resourceLoader->LoadString(IDS_INFO_TIP_COPY_ITEM_PATH);

	CreateButtonTooltips();
}

InfoTipPopup::~InfoTipPopup()
{
	if (m_hwnd)
	{
		DestroyWindow(m_hwnd);
	}
}

LRESULT CALLBACK InfoTipPopup::WndProcStub(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (msg == WM_NCCREATE)
	{
		auto createStruct = reinterpret_cast<CREATESTRUCT *>(lParam);
		SetWindowLongPtr(hwnd, GWLP_USERDATA,
			reinterpret_cast<LONG_PTR>(createStruct->lpCreateParams));
	}

	auto popup = reinterpret_cast<InfoTipPopup *>(GetWindowLongPtr(hwnd, GWLP_USERDATA));

	if (!popup)
	{
		return DefWindowProc(hwnd, msg, wParam, lParam);
	}

	return popup->WndProc(hwnd, msg, wParam, lParam);
}

bool InfoTipPopup::RegisterWindowClass(HINSTANCE instance)
{
	WNDCLASSEX windowClass = {};
	windowClass.cbSize = sizeof(windowClass);
	windowClass.lpfnWndProc = WndProcStub;
	windowClass.hInstance = instance;
	windowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
	windowClass.lpszClassName = WINDOW_CLASS_NAME;

	return RegisterClassEx(&windowClass) != 0;
}

HWND InfoTipPopup::GetHWND() const
{
	return m_hwnd;
}

void InfoTipPopup::SetCopyNameCallback(CopyItemCallback callback)
{
	m_copyNameCallback = std::move(callback);
}

void InfoTipPopup::SetCopyPathCallback(CopyItemCallback callback)
{
	m_copyPathCallback = std::move(callback);
}

void InfoTipPopup::Show(const POINT &pointScreen, const std::wstring &text)
{
	UpdateDpi();
	LoadIcons();

	m_text = text;

	// The window is first moved to the requested position (at its current size), so that
	// UpdateLayout() can clamp the final position to the correct monitor.
	SetWindowPos(m_hwnd, HWND_TOPMOST, pointScreen.x, pointScreen.y, 0, 0,
		SWP_NOSIZE | SWP_NOACTIVATE);
	UpdateLayout();
	SetWindowPos(m_hwnd, HWND_TOPMOST, 0, 0, 0, 0,
		SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void InfoTipPopup::Hide()
{
	if (!IsVisible())
	{
		return;
	}

	ShowWindow(m_hwnd, SW_HIDE);
	m_hotButton.reset();
	m_pressedButton.reset();
	m_trackingMouseLeave = false;
}

void InfoTipPopup::SetText(const std::wstring &text)
{
	m_text = text;
	UpdateLayout();
	InvalidateRect(m_hwnd, nullptr, FALSE);
}

bool InfoTipPopup::IsVisible() const
{
	return IsWindowVisible(m_hwnd);
}

void InfoTipPopup::UpdateDpi()
{
	m_dpi = DpiCompatibility::GetInstance().GetDpiForWindow(m_ownerWindow);
	m_iconSize = MulDiv(ICON_SIZE_96DPI, m_dpi, 96);
	m_toolbarRowHeight = m_iconSize + MulDiv(TOOLBAR_ROW_PADDING * 2, m_dpi, 96);
	m_buttonWidth = m_iconSize + MulDiv(BUTTON_PADDING * 2, m_dpi, 96);

	// The info tip text is drawn with the same font the listview uses (i.e. the main font set in
	// the options).
	auto ownerFont = reinterpret_cast<HFONT>(SendMessage(m_ownerWindow, WM_GETFONT, 0, 0));

	if (!ownerFont)
	{
		ownerFont = reinterpret_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
	}

	LOGFONT logFont = {};
	GetObject(ownerFont, sizeof(logFont), &logFont);
	m_font.reset(CreateFontIndirect(&logFont));
}

// Creates the tooltip for the copy buttons. Each button has its own tool, with a localized
// description of the button (the tools are subclassed, so mouse messages are relayed to the
// tooltip automatically).
void InfoTipPopup::CreateButtonTooltips()
{
	m_tooltip.reset(CreateTooltipControl(m_hwnd));
	CHECK(m_tooltip);

	m_darkModeManager->AllowDarkModeForWindow(m_tooltip.get(),
		m_darkModeManager->IsDarkModeEnabled());
	SetWindowTheme(m_tooltip.get(), L"Explorer", nullptr);

	AddButtonTooltip(COPY_NAME_BUTTON_INDEX, m_copyNameTooltipText);
	AddButtonTooltip(COPY_PATH_BUTTON_INDEX, m_copyPathTooltipText);
}

void InfoTipPopup::AddButtonTooltip(int buttonIndex, const std::wstring &tooltipText)
{
	TOOLINFO toolInfo = {};
	toolInfo.cbSize = sizeof(toolInfo);
	toolInfo.uFlags = TTF_SUBCLASS;
	toolInfo.hwnd = m_hwnd;
	toolInfo.uId = buttonIndex;
	toolInfo.rect = GetButtonRect(buttonIndex);
	toolInfo.lpszText = const_cast<LPWSTR>(tooltipText.c_str());
	SendMessage(m_tooltip.get(), TTM_ADDTOOL, 0, reinterpret_cast<LPARAM>(&toolInfo));
}

void InfoTipPopup::UpdateButtonTooltipRects()
{
	if (!m_tooltip)
	{
		return;
	}

	for (int i = 0; i < NUM_BUTTONS; i++)
	{
		TOOLINFO toolInfo = {};
		toolInfo.cbSize = sizeof(toolInfo);
		toolInfo.hwnd = m_hwnd;
		toolInfo.uId = i;
		toolInfo.rect = GetButtonRect(i);
		SendMessage(m_tooltip.get(), TTM_NEWTOOLRECT, 0, reinterpret_cast<LPARAM>(&toolInfo));
	}
}

void InfoTipPopup::LoadIcons()
{
	auto dpiScaledIcon = [this](Icon iconId)
	{
		auto bitmap =
			m_resourceLoader->LoadBitmapForDpi(iconId, ICON_SIZE_96DPI, ICON_SIZE_96DPI, m_dpi);

		wil::unique_hbitmap hbitmap;
		HRESULT hr = ImageInterop::CreateHBITMAPFromWICBitmap(bitmap.get(),
			ImageInterop::AlphaMode::Straight, hbitmap);
		CHECK(SUCCEEDED(hr));

		// The mask isn't used here, since the bitmap is 32bpp and the alpha channel is used when
		// the icon is drawn.
		wil::unique_hbitmap mask(CreateBitmap(m_iconSize, m_iconSize, 1, 1, nullptr));

		ICONINFO iconInfo = {};
		iconInfo.fIcon = TRUE;
		iconInfo.hbmMask = mask.get();
		iconInfo.hbmColor = hbitmap.get();

		wil::unique_hicon newIcon(CreateIconIndirect(&iconInfo));
		CHECK(newIcon);
		return newIcon;
	};

	m_copyNameIcon = dpiScaledIcon(Icon::CopyName);
	m_copyPathIcon = dpiScaledIcon(Icon::CopyPath);
}

// Updates the size of the window, based on the current text. The window remains anchored at its
// current top-left position, clamped to the work area of the monitor it's on.
void InfoTipPopup::UpdateLayout()
{
	HDC hdc = GetDC(m_hwnd);
	auto previousFont = SelectObject(hdc, m_font.get());

	int maxWidth = MulDiv(MAX_WIDTH_96DPI, m_dpi, 96);
	int textPadding = MulDiv(TEXT_PADDING, m_dpi, 96);
	int borderSize = MulDiv(BORDER_SIZE, m_dpi, 96);
	int buttonGap = MulDiv(BUTTON_GAP, m_dpi, 96);

	int toolbarRowWidth = (NUM_BUTTONS * m_buttonWidth) + ((NUM_BUTTONS - 1) * buttonGap);

	RECT textRect = {};
	DrawText(hdc, m_text.c_str(), -1, &textRect, DT_CALCRECT | DT_NOPREFIX);
	int unwrappedTextWidth = textRect.right - textRect.left;

	int windowWidth =
		std::clamp(std::max(unwrappedTextWidth, toolbarRowWidth) + 2 * textPadding + 2 * borderSize,
			toolbarRowWidth + 2 * textPadding + 2 * borderSize, maxWidth);

	RECT wrappedRect = { 0, 0, windowWidth - 2 * textPadding - 2 * borderSize, 0 };
	DrawText(hdc, m_text.c_str(), -1, &wrappedRect, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
	int textHeight = wrappedRect.bottom - wrappedRect.top;

	SelectObject(hdc, previousFont);
	ReleaseDC(m_hwnd, hdc);

	int windowHeight = m_toolbarRowHeight + textHeight + 2 * textPadding + 2 * borderSize;

	RECT windowRect = {};
	GetWindowRect(m_hwnd, &windowRect);

	auto monitor = MonitorFromPoint({ windowRect.left, windowRect.top }, MONITOR_DEFAULTTONEAREST);
	MONITORINFO monitorInfo = {};
	monitorInfo.cbSize = sizeof(monitorInfo);
	GetMonitorInfo(monitor, &monitorInfo);

	int x = std::clamp(windowRect.left, monitorInfo.rcWork.left,
		std::max(monitorInfo.rcWork.left, monitorInfo.rcWork.right - windowWidth));
	int y = std::clamp(windowRect.top, monitorInfo.rcWork.top,
		std::max(monitorInfo.rcWork.top, monitorInfo.rcWork.bottom - windowHeight));

	SetWindowPos(m_hwnd, nullptr, x, y, windowWidth, windowHeight, SWP_NOZORDER | SWP_NOACTIVATE);

	UpdateButtonTooltipRects();
}

LRESULT InfoTipPopup::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg)
	{
	case WM_PAINT:
	{
		PAINTSTRUCT paintStruct;
		HDC hdc = BeginPaint(hwnd, &paintStruct);
		OnPaint(hdc);
		EndPaint(hwnd, &paintStruct);
	}
		return 0;

	case WM_ERASEBKGND:
		return 1;

	case WM_MOUSEMOVE:
		OnMouseMove();
		break;

	case WM_MOUSELEAVE:
		OnMouseLeave();
		break;

	case WM_LBUTTONDOWN:
		OnLButtonDown();
		return 0;

	case WM_LBUTTONUP:
		OnLButtonUp();
		return 0;
	}

	return DefWindowProc(hwnd, msg, wParam, lParam);
}

void InfoTipPopup::OnPaint(HDC hdc)
{
	RECT clientRect;
	GetClientRect(m_hwnd, &clientRect);

	int borderSize = MulDiv(BORDER_SIZE, m_dpi, 96);

	HDC memoryDC = CreateCompatibleDC(hdc);
	auto memoryBitmap = CreateCompatibleBitmap(hdc, clientRect.right - clientRect.left,
		clientRect.bottom - clientRect.top);
	auto previousBitmap = SelectObject(memoryDC, memoryBitmap);

	auto previousFont = SelectObject(memoryDC, m_font.get());

	RECT backgroundRect = clientRect;
	auto backgroundBrush = CreateSolidBrush(GetBackgroundColor());
	FillRect(memoryDC, &backgroundRect, backgroundBrush);
	DeleteObject(backgroundBrush);

	auto borderBrush = CreateSolidBrush(GetBorderColor());
	RECT borderRect = { clientRect.left, clientRect.top, clientRect.left + borderSize,
		clientRect.bottom };
	FillRect(memoryDC, &borderRect, borderBrush);
	borderRect = { clientRect.right - borderSize, clientRect.top, clientRect.right,
		clientRect.bottom };
	FillRect(memoryDC, &borderRect, borderBrush);
	borderRect = { clientRect.left, clientRect.top, clientRect.right, clientRect.top + borderSize };
	FillRect(memoryDC, &borderRect, borderBrush);
	borderRect = { clientRect.left, clientRect.bottom - borderSize, clientRect.right,
		clientRect.bottom };
	FillRect(memoryDC, &borderRect, borderBrush);
	DeleteObject(borderBrush);

	for (int i = 0; i < NUM_BUTTONS; i++)
	{
		DrawButton(memoryDC, i);
	}

	DrawTextSection(memoryDC, clientRect);

	SelectObject(memoryDC, previousFont);

	BitBlt(hdc, 0, 0, clientRect.right - clientRect.left, clientRect.bottom - clientRect.top,
		memoryDC, 0, 0, SRCCOPY);

	SelectObject(memoryDC, previousBitmap);
	DeleteObject(memoryBitmap);
	DeleteDC(memoryDC);
}

void InfoTipPopup::DrawTextSection(HDC hdc, const RECT &clientRect)
{
	if (m_text.empty())
	{
		return;
	}

	int textPadding = MulDiv(TEXT_PADDING, m_dpi, 96);
	int borderSize = MulDiv(BORDER_SIZE, m_dpi, 96);

	RECT textRect = { clientRect.left + borderSize + textPadding,
		clientRect.top + borderSize + m_toolbarRowHeight + textPadding,
		clientRect.right - borderSize - textPadding, clientRect.bottom - borderSize - textPadding };

	SetBkMode(hdc, TRANSPARENT);
	SetTextColor(hdc, GetTextColor());
	DrawText(hdc, m_text.c_str(), -1, &textRect, DT_WORDBREAK | DT_NOPREFIX | DT_EXTERNALLEADING);
}

void InfoTipPopup::DrawButton(HDC hdc, int buttonIndex)
{
	RECT buttonRect = GetButtonRect(buttonIndex);

	if (m_hotButton && *m_hotButton == buttonIndex)
	{
		COLORREF hotColor = (m_pressedButton && *m_pressedButton == buttonIndex)
			? GetButtonPressedColor()
			: GetButtonHotColor();
		auto hotBrush = CreateSolidBrush(hotColor);
		FillRect(hdc, &buttonRect, hotBrush);
		DeleteObject(hotBrush);
	}

	HICON icon =
		(buttonIndex == COPY_NAME_BUTTON_INDEX) ? m_copyNameIcon.get() : m_copyPathIcon.get();

	int iconX = buttonRect.left + ((buttonRect.right - buttonRect.left) - m_iconSize) / 2;
	int iconY = buttonRect.top + ((buttonRect.bottom - buttonRect.top) - m_iconSize) / 2;
	DrawIconEx(hdc, iconX, iconY, icon, m_iconSize, m_iconSize, 0, nullptr, DI_NORMAL);
}

RECT InfoTipPopup::GetButtonRect(int buttonIndex) const
{
	int textPadding = MulDiv(TEXT_PADDING, m_dpi, 96);
	int borderSize = MulDiv(BORDER_SIZE, m_dpi, 96);
	int buttonGap = MulDiv(BUTTON_GAP, m_dpi, 96);

	RECT buttonRect = {};
	buttonRect.left = borderSize + textPadding + (buttonIndex * (m_buttonWidth + buttonGap));
	buttonRect.right = buttonRect.left + m_buttonWidth;
	buttonRect.top = borderSize;
	buttonRect.bottom = buttonRect.top + m_toolbarRowHeight;

	return buttonRect;
}

std::optional<int> InfoTipPopup::GetButtonAtPoint(const POINT &point) const
{
	for (int i = 0; i < NUM_BUTTONS; i++)
	{
		RECT buttonRect = GetButtonRect(i);

		if (PtInRect(&buttonRect, point))
		{
			return i;
		}
	}

	return std::nullopt;
}

POINT InfoTipPopup::GetCursorClientPosition() const
{
	POINT cursorPos;
	GetCursorPos(&cursorPos);
	ScreenToClient(m_hwnd, &cursorPos);
	return cursorPos;
}

void InfoTipPopup::OnMouseMove()
{
	POINT cursorPos = GetCursorClientPosition();
	std::optional<int> button = GetButtonAtPoint(cursorPos);

	if (!m_trackingMouseLeave)
	{
		TRACKMOUSEEVENT trackMouseEvent = {};
		trackMouseEvent.cbSize = sizeof(trackMouseEvent);
		trackMouseEvent.dwFlags = TME_LEAVE;
		trackMouseEvent.hwndTrack = m_hwnd;
		TrackMouseEvent(&trackMouseEvent);
		m_trackingMouseLeave = true;
	}

	if (button != m_hotButton)
	{
		m_hotButton = button;
		InvalidateRect(m_hwnd, nullptr, FALSE);
	}
}

void InfoTipPopup::OnMouseLeave()
{
	m_trackingMouseLeave = false;
	m_hotButton.reset();
	m_pressedButton.reset();

	// The popup is hidden when the mouse leaves it. Note that the listview is responsible for
	// hiding the popup when the mouse moves off the item (without moving onto the popup).
	Hide();
}

void InfoTipPopup::OnLButtonDown()
{
	m_pressedButton = GetButtonAtPoint(GetCursorClientPosition());
	InvalidateRect(m_hwnd, nullptr, FALSE);
}

void InfoTipPopup::OnLButtonUp()
{
	POINT cursorPos = GetCursorClientPosition();
	std::optional<int> button = GetButtonAtPoint(cursorPos);

	std::optional<int> pressedButton = m_pressedButton;
	m_pressedButton.reset();
	InvalidateRect(m_hwnd, nullptr, FALSE);

	if (!button || !pressedButton || *button != *pressedButton)
	{
		return;
	}

	if (*button == COPY_NAME_BUTTON_INDEX && m_copyNameCallback)
	{
		m_copyNameCallback();
	}
	else if (*button == COPY_PATH_BUTTON_INDEX && m_copyPathCallback)
	{
		m_copyPathCallback();
	}

	Hide();
}

COLORREF InfoTipPopup::GetBackgroundColor() const
{
	if (m_darkModeManager->IsDarkModeEnabled())
	{
		return RGB(43, 43, 43);
	}

	return RGB(255, 255, 255);
}

COLORREF InfoTipPopup::GetBorderColor() const
{
	if (m_darkModeManager->IsDarkModeEnabled())
	{
		return RGB(86, 86, 86);
	}

	return RGB(118, 118, 118);
}

COLORREF InfoTipPopup::GetTextColor() const
{
	if (m_darkModeManager->IsDarkModeEnabled())
	{
		return RGB(255, 255, 255);
	}

	return RGB(0, 0, 0);
}

COLORREF InfoTipPopup::GetButtonHotColor() const
{
	if (m_darkModeManager->IsDarkModeEnabled())
	{
		return RGB(62, 62, 62);
	}

	return RGB(229, 229, 229);
}

COLORREF InfoTipPopup::GetButtonPressedColor() const
{
	if (m_darkModeManager->IsDarkModeEnabled())
	{
		return RGB(82, 82, 82);
	}

	return RGB(204, 204, 204);
}
