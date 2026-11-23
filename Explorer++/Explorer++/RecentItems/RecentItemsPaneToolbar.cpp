// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#include "stdafx.h"
#include "RecentItemsPaneToolbar.h"
#include "MainResource.h"
#include "RecentItemsPaneToolbarView.h"
#include "ResourceLoader.h"
#include <wil/resource.h>

RecentItemsPaneToolbar::ModeButton::ModeButton(RecentItemsPaneToolbar *toolbar,
	RecentItemsPaneMode mode, const std::wstring &text) :
	ToolbarButton(std::bind(&ModeButton::OnClicked, this)),
	m_toolbar(toolbar),
	m_mode(mode),
	m_text(text)
{
}

std::wstring RecentItemsPaneToolbar::ModeButton::GetText() const
{
	return m_text;
}

std::optional<int> RecentItemsPaneToolbar::ModeButton::GetImageIndex() const
{
	return std::nullopt;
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

RecentItemsPaneToolbar::RecentItemsPaneToolbar(RecentItemsPaneToolbarView *view,
	const ResourceLoader *resourceLoader, RecentItemsPaneMode initialMode,
	ModeChangedCallback modeChangedCallback) :
	m_mode(initialMode),
	m_modeChangedCallback(modeChangedCallback)
{
	auto historyButton = std::make_unique<ModeButton>(this, RecentItemsPaneMode::History,
		resourceLoader->LoadString(IDS_RECENT_ITEMS_PANE_HISTORY));
	m_historyButton = historyButton.get();
	view->AddButton(std::move(historyButton), 0);

	auto frequentLocationsButton =
		std::make_unique<ModeButton>(this, RecentItemsPaneMode::FrequentLocations,
			resourceLoader->LoadString(IDS_RECENT_ITEMS_PANE_FREQUENT_LOCATIONS));
	m_frequentLocationsButton = frequentLocationsButton.get();
	view->AddButton(std::move(frequentLocationsButton), 1);
}

RecentItemsPaneMode RecentItemsPaneToolbar::GetMode() const
{
	return m_mode;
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
