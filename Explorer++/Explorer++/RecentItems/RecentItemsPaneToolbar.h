// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#pragma once

#include "RecentItemsPaneMode.h"
#include "ResourceHelper.h"
#include "ToolbarViewBase.h"
#include <boost/signals2.hpp>
#include <wil/resource.h>
#include <functional>
#include <vector>

struct Config;
class RecentItemsPaneToolbarView;
class ResourceLoader;
class ToolbarButton;

// Manages the toolbars shown at the top of the recent items pane. The mode toggle (two buttons,
// one for each mode, with the active mode shown as checked) and the file toggle are on the left
// toolbar. The sort mode toggle (two buttons, one for each sort mode, with the active sort mode
// shown as checked) is on a separate right-aligned toolbar. The file button is drawn in gray when
// unchecked, to indicate that file entries aren't currently shown.
class RecentItemsPaneToolbar
{
public:
	using ModeChangedCallback = std::function<void(RecentItemsPaneMode mode)>;
	using ShowFilesChangedCallback = std::function<void(bool showFiles)>;
	using SortModeChangedCallback = std::function<void(RecentItemsPaneSortMode sortMode)>;

	RecentItemsPaneToolbar(RecentItemsPaneToolbarView *toolbarView,
		RecentItemsPaneToolbarView *rightToolbarView, const ResourceLoader *resourceLoader,
		const Config *config, RecentItemsPaneMode initialMode, RecentItemsPaneSortMode initialSortMode,
		bool initialShowFiles, ModeChangedCallback modeChangedCallback,
		SortModeChangedCallback sortModeChangedCallback,
		ShowFilesChangedCallback showFilesChangedCallback);

	RecentItemsPaneMode GetMode() const;
	RecentItemsPaneSortMode GetSortMode() const;
	bool GetShowFiles() const;

private:
	class ModeButton : public ToolbarButton
	{
	public:
		ModeButton(RecentItemsPaneToolbar *toolbar, RecentItemsPaneMode mode,
			const std::wstring &text, int imageIndex);

		std::wstring GetText() const override;
		std::optional<int> GetImageIndex() const override;
		bool ShouldShowText() const override;
		bool IsChecked() const override;

		// Updates the appearance of the button (e.g. when the checked state changes).
		void NotifyUpdated();

	private:
		void OnClicked();

		RecentItemsPaneToolbar *const m_toolbar;
		const RecentItemsPaneMode m_mode;
		const std::wstring m_text;
		const int m_imageIndex;
	};

	class FileToggleButton : public ToolbarButton
	{
	public:
		FileToggleButton(RecentItemsPaneToolbar *toolbar, const std::wstring &text,
			int colorImageIndex, int grayscaleImageIndex, bool initialShowFiles);

		std::wstring GetText() const override;
		std::optional<int> GetImageIndex() const override;
		bool ShouldShowText() const override;
		bool IsChecked() const override;

		// Updates the appearance of the button (e.g. when the checked state changes).
		void NotifyUpdated();

	private:
		void OnClicked();

		RecentItemsPaneToolbar *const m_toolbar;
		const std::wstring m_text;
		const int m_colorImageIndex;
		const int m_grayscaleImageIndex;
		bool m_checked;
	};

	class SortModeButton : public ToolbarButton
	{
	public:
		SortModeButton(RecentItemsPaneToolbar *toolbar, RecentItemsPaneSortMode sortMode,
			const std::wstring &text, int imageIndex);

		std::wstring GetText() const override;
		std::optional<int> GetImageIndex() const override;
		bool ShouldShowText() const override;
		bool IsChecked() const override;

		// Updates the appearance of the button (e.g. when the checked state changes).
		void NotifyUpdated();

	private:
		void OnClicked();

		RecentItemsPaneToolbar *const m_toolbar;
		const RecentItemsPaneSortMode m_sortMode;
		const std::wstring m_text;
		const int m_imageIndex;
	};

	void SetMode(RecentItemsPaneMode mode);
	void OnModeButtonClicked(RecentItemsPaneMode mode);
	void SetSortMode(RecentItemsPaneSortMode sortMode);
	void OnSortModeButtonClicked(RecentItemsPaneSortMode sortMode);
	void OnFileToggleButtonClicked(bool showFiles);
	void SetShowFiles(bool showFiles);
	void CreateImageLists(const ResourceLoader *resourceLoader, UINT dpi);
	void SetToolbarImageList();
	void OnUseLargeToolbarIconsUpdated(BOOL newValue);

	RecentItemsPaneToolbarView *m_toolbarView = nullptr;
	RecentItemsPaneToolbarView *m_rightToolbarView = nullptr;
	const Config *m_config = nullptr;
	RecentItemsPaneMode m_mode;
	RecentItemsPaneSortMode m_sortMode;
	bool m_showFiles;
	ModeChangedCallback m_modeChangedCallback;
	SortModeChangedCallback m_sortModeChangedCallback;
	ShowFilesChangedCallback m_showFilesChangedCallback;
	ModeButton *m_historyButton = nullptr;
	ModeButton *m_frequentLocationsButton = nullptr;
	FileToggleButton *m_fileToggleButton = nullptr;
	SortModeButton *m_sortDefaultButton = nullptr;
	SortModeButton *m_sortAlphabeticalButton = nullptr;
	int m_fileGrayscaleImageIndex = -1;
	wil::unique_himagelist m_imageListSmall;
	wil::unique_himagelist m_imageListLarge;
	IconImageListMapping m_imageListMappings;
	std::vector<boost::signals2::scoped_connection> m_connections;
};
