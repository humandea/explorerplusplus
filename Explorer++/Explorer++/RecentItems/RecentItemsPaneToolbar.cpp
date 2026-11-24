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
	const std::wstring &text, int imageIndex, bool initialShowFiles) :
	ToolbarButton(std::bind(&FileToggleButton::OnClicked, this)),
	m_toolbar(toolbar),
	m_text(text),
	m_imageIndex(imageIndex),
	m_checked(initialShowFiles)
{
}

std::wstring RecentItemsPaneToolbar::FileToggleButton::GetText() const
{
	return m_text;
}

std::optional<int> RecentItemsPaneToolbar::FileToggleButton::GetImageIndex() const
{
	return m_imageIndex;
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

RecentItemsPaneToolbar::RecentItemsPaneToolbar(RecentItemsPaneToolbarView *view,
	const ResourceLoader *resourceLoader, RecentItemsPaneMode initialMode, bool initialShowFiles,
	ModeChangedCallback modeChangedCallback, ShowFilesChangedCallback showFilesChangedCallback) :
	m_mode(initialMode),
	m_showFiles(initialShowFiles),
	m_modeChangedCallback(modeChangedCallback),
	m_showFilesChangedCallback(showFilesChangedCallback)
{
	auto &dpiCompatibility = DpiCompatibility::GetInstance();
	UINT dpi = dpiCompatibility.GetDpiForWindow(view->GetHWND());
	int iconWidth = dpiCompatibility.GetSystemMetricsForDpi(SM_CXSMICON, dpi);
	int iconHeight = dpiCompatibility.GetSystemMetricsForDpi(SM_CYSMICON, dpi);

	std::tie(m_imageList, m_imageListMappings) = ResourceHelper::CreateIconImageList(resourceLoader,
		iconWidth, iconHeight, { Icon::History, Icon::Frequent, Icon::File });

	view->SetImageList(m_imageList.get());

	auto historyButton = std::make_unique<ModeButton>(this, RecentItemsPaneMode::History,
		resourceLoader->LoadString(IDS_RECENT_ITEMS_PANE_HISTORY),
		m_imageListMappings.at(Icon::History));
	m_historyButton = historyButton.get();
	view->AddButton(std::move(historyButton), 0);

	auto frequentLocationsButton =
		std::make_unique<ModeButton>(this, RecentItemsPaneMode::FrequentLocations,
			resourceLoader->LoadString(IDS_RECENT_ITEMS_PANE_FREQUENT_LOCATIONS),
			m_imageListMappings.at(Icon::Frequent));
	m_frequentLocationsButton = frequentLocationsButton.get();
	view->AddButton(std::move(frequentLocationsButton), 1);

	auto fileToggleButton = std::make_unique<FileToggleButton>(this,
		resourceLoader->LoadString(IDS_RECENT_ITEMS_PANE_FILES), m_imageListMappings.at(Icon::File),
		m_showFiles);
	m_fileToggleButton = fileToggleButton.get();
	view->AddButton(std::move(fileToggleButton), 2);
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
