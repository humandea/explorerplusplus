// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#pragma once

#include "RecentItemsPaneMode.h"
#include "ToolbarViewBase.h"
#include <functional>

class RecentItemsPaneToolbarView;
class ResourceLoader;

// Manages the mode toggle shown at the top of the recent items pane. The toggle consists of two
// buttons, one for each mode, with the active mode shown as checked.
class RecentItemsPaneToolbar
{
public:
	using ModeChangedCallback = std::function<void(RecentItemsPaneMode mode)>;

	RecentItemsPaneToolbar(RecentItemsPaneToolbarView *view, const ResourceLoader *resourceLoader,
		RecentItemsPaneMode initialMode, ModeChangedCallback modeChangedCallback);

	RecentItemsPaneMode GetMode() const;

private:
	class ModeButton : public ToolbarButton
	{
	public:
		ModeButton(RecentItemsPaneToolbar *toolbar, RecentItemsPaneMode mode,
			const std::wstring &text);

		std::wstring GetText() const override;
		std::optional<int> GetImageIndex() const override;
		bool IsChecked() const override;

		// Updates the appearance of the button (e.g. when the checked state changes).
		void NotifyUpdated();

	private:
		void OnClicked();

		RecentItemsPaneToolbar *const m_toolbar;
		const RecentItemsPaneMode m_mode;
		const std::wstring m_text;
	};

	void SetMode(RecentItemsPaneMode mode);
	void OnModeButtonClicked(RecentItemsPaneMode mode);

	RecentItemsPaneMode m_mode;
	ModeChangedCallback m_modeChangedCallback;
	ModeButton *m_historyButton = nullptr;
	ModeButton *m_frequentLocationsButton = nullptr;
};
