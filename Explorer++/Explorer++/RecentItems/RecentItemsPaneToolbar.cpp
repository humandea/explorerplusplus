// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#include "stdafx.h"
#include "RecentItemsPaneToolbar.h"
#include "MainResource.h"
#include "RecentItemsPaneToolbarView.h"
#include "ResourceHelper.h"
#include "ResourceLoader.h"
#include "../Helper/DpiCompatibility.h"
#include <vector>

namespace
{

// Returns a grayscale version of the specified bitmap, with the alpha channel preserved. Used to
// draw the file toggle button in a muted state when it's not checked.
wil::unique_hbitmap CreateGrayscaleBitmap(HBITMAP source)
{
	BITMAP bitmap = {};
	if (GetObject(source, sizeof(bitmap), &bitmap) == 0)
	{
		return nullptr;
	}

	int width = bitmap.bmWidth;
	int height = abs(bitmap.bmHeight);

	BITMAPINFO info = {};
	info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	info.bmiHeader.biWidth = width;
	info.bmiHeader.biHeight = -height;
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	info.bmiHeader.biCompression = BI_RGB;

	std::vector<BYTE> pixels(static_cast<size_t>(width) * height * 4);
	HDC dc = GetDC(nullptr);
	if (!GetDIBits(dc, source, 0, height, pixels.data(), &info, DIB_RGB_COLORS))
	{
		ReleaseDC(nullptr, dc);
		return nullptr;
	}
	ReleaseDC(nullptr, dc);

	for (size_t i = 0; (i + 3) < pixels.size(); i += 4)
	{
		BYTE gray =
			static_cast<BYTE>((pixels[i + 2] * 299 + pixels[i + 1] * 587 + pixels[i] * 114) / 1000);
		pixels[i] = gray;
		pixels[i + 1] = gray;
		pixels[i + 2] = gray;
	}

	void *bits = nullptr;
	wil::unique_hbitmap grayBitmap(
		CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0));

	if (!grayBitmap || !bits)
	{
		return nullptr;
	}

	memcpy(bits, pixels.data(), pixels.size());

	return grayBitmap;
}

}

RecentItemsPaneToolbar::ModeButton::ModeButton(RecentItemsPaneToolbar *toolbar,
	RecentItemsPaneMode mode, const std::wstring &text, int imageIndex) :
	ToolbarButton(std::bind(&ModeButton::OnClicked, this)),
	m_toolbar(toolbar),
	m_mode(mode),
	m_text(text),
	m_imageIndex(imageIndex)
{
}

std::wstring RecentItemsPaneToolbar::ModeButton::GetText() const
{
	return m_text;
}

std::optional<int> RecentItemsPaneToolbar::ModeButton::GetImageIndex() const
{
	return m_imageIndex;
}

bool RecentItemsPaneToolbar::ModeButton::ShouldShowText() const
{
	// These buttons are icon-only.
	return false;
}

bool RecentItemsPaneToolbar::ModeButton::IsChecked() const
{
	return m_toolbar->GetMode() == m_mode;
}

void RecentItemsPaneToolbar::ModeButton::NotifyUpdated()
{
	NotifyParentOfUpdate();
}

void RecentItemsPaneToolbar::ModeButton::OnClicked()
{
	m_toolbar->OnModeButtonClicked(m_mode);
}

RecentItemsPaneToolbar::FileToggleButton::FileToggleButton(RecentItemsPaneToolbar *toolbar,
	const std::wstring &text, int colorImageIndex, int grayscaleImageIndex, bool initialShowFiles) :
	ToolbarButton(std::bind(&FileToggleButton::OnClicked, this)),
	m_toolbar(toolbar),
	m_text(text),
	m_colorImageIndex(colorImageIndex),
	m_grayscaleImageIndex(grayscaleImageIndex),
	m_checked(initialShowFiles)
{
}

std::wstring RecentItemsPaneToolbar::FileToggleButton::GetText() const
{
	return m_text;
}

std::optional<int> RecentItemsPaneToolbar::FileToggleButton::GetImageIndex() const
{
	// The button is drawn in gray when unchecked, to indicate that file entries aren't currently
	// shown.
	return m_checked ? m_colorImageIndex : m_grayscaleImageIndex;
}

bool RecentItemsPaneToolbar::FileToggleButton::ShouldShowText() const
{
	// This button is icon-only.
	return false;
}

bool RecentItemsPaneToolbar::FileToggleButton::IsChecked() const
{
	return m_checked;
}

void RecentItemsPaneToolbar::FileToggleButton::NotifyUpdated()
{
	NotifyParentOfUpdate();
}

void RecentItemsPaneToolbar::FileToggleButton::OnClicked()
{
	m_checked = !m_checked;
	NotifyParentOfUpdate();
	m_toolbar->OnFileToggleButtonClicked(m_checked);
}

RecentItemsPaneToolbar::RecentItemsPaneToolbar(RecentItemsPaneToolbarView *toolbarView,
	RecentItemsPaneToolbarView *fileToolbarView, const ResourceLoader *resourceLoader,
	RecentItemsPaneMode initialMode, bool initialShowFiles, ModeChangedCallback modeChangedCallback,
	ShowFilesChangedCallback showFilesChangedCallback) :
	m_mode(initialMode),
	m_showFiles(initialShowFiles),
	m_modeChangedCallback(modeChangedCallback),
	m_showFilesChangedCallback(showFilesChangedCallback)
{
	auto &dpiCompatibility = DpiCompatibility::GetInstance();
	UINT dpi = dpiCompatibility.GetDpiForWindow(toolbarView->GetHWND());
	int iconWidth = dpiCompatibility.GetSystemMetricsForDpi(SM_CXSMICON, dpi);
	int iconHeight = dpiCompatibility.GetSystemMetricsForDpi(SM_CYSMICON, dpi);

	std::tie(m_imageList, m_imageListMappings) = ResourceHelper::CreateIconImageList(resourceLoader,
		iconWidth, iconHeight, { Icon::History, Icon::Frequent, Icon::File });

	// A grayscale copy of the file icon is added as well; it's shown when the file toggle is
	// unchecked (i.e. when file entries aren't currently displayed).
	wil::unique_hbitmap fileBitmap =
		resourceLoader->LoadBitmapFromPNGAndScale(Icon::File, iconWidth, iconHeight);
	wil::unique_hbitmap fileGrayscaleBitmap = CreateGrayscaleBitmap(fileBitmap.get());
	int fileGrayscaleImageIndex =
		ImageList_Add(m_imageList.get(), fileGrayscaleBitmap.get(), nullptr);
	CHECK_NE(fileGrayscaleImageIndex, -1);

	int fileColorImageIndex = m_imageListMappings.at(Icon::File);

	toolbarView->SetImageList(m_imageList.get());
	fileToolbarView->SetImageList(m_imageList.get());

	auto historyButton = std::make_unique<ModeButton>(this, RecentItemsPaneMode::History,
		resourceLoader->LoadString(IDS_RECENT_ITEMS_PANE_HISTORY),
		m_imageListMappings.at(Icon::History));
	m_historyButton = historyButton.get();
	toolbarView->AddButton(std::move(historyButton), 0);

	auto frequentLocationsButton =
		std::make_unique<ModeButton>(this, RecentItemsPaneMode::FrequentLocations,
			resourceLoader->LoadString(IDS_RECENT_ITEMS_PANE_FREQUENT_LOCATIONS),
			m_imageListMappings.at(Icon::Frequent));
	m_frequentLocationsButton = frequentLocationsButton.get();
	toolbarView->AddButton(std::move(frequentLocationsButton), 1);

	auto fileToggleButton = std::make_unique<FileToggleButton>(this,
		resourceLoader->LoadString(IDS_RECENT_ITEMS_PANE_FILES), fileColorImageIndex,
		fileGrayscaleImageIndex, m_showFiles);
	m_fileToggleButton = fileToggleButton.get();
	fileToolbarView->AddButton(std::move(fileToggleButton), 0);
}

RecentItemsPaneMode RecentItemsPaneToolbar::GetMode() const
{
	return m_mode;
}

bool RecentItemsPaneToolbar::GetShowFiles() const
{
	return m_showFiles;
}

void RecentItemsPaneToolbar::OnModeButtonClicked(RecentItemsPaneMode mode)
{
	if (mode == m_mode)
	{
		return;
	}

	SetMode(mode);
}

void RecentItemsPaneToolbar::SetMode(RecentItemsPaneMode mode)
{
	m_mode = mode;

	// The checked state of the buttons is based on the current mode, so both buttons need to be
	// updated.
	m_historyButton->NotifyUpdated();
	m_frequentLocationsButton->NotifyUpdated();

	if (m_modeChangedCallback)
	{
		m_modeChangedCallback(m_mode);
	}
}

void RecentItemsPaneToolbar::OnFileToggleButtonClicked(bool showFiles)
{
	SetShowFiles(showFiles);
}

void RecentItemsPaneToolbar::SetShowFiles(bool showFiles)
{
	m_showFiles = showFiles;

	m_fileToggleButton->NotifyUpdated();

	if (m_showFilesChangedCallback)
	{
		m_showFilesChangedCallback(m_showFiles);
	}
}
