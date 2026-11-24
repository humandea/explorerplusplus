// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#pragma once

#include "MainFontSetter.h"
#include "RecentItemsPaneMode.h"
#include "RecentItemsPaneToolbar.h"
#include "RecentItemsTreeDelegate.h"
#include "Theme.h"
#include "TreeView.h"
#include "../Helper/Pidl.h"
#include <boost/signals2.hpp>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

class AppServices;
class BrowserWindow;
class DebugRecentItemsDataSource;
class IconFetcher;
class RecentItemsIconManager;
class RecentItemsPaneView;
class RecentTreeViewAdapter;

// Manages the recent items pane: the tree, the mode toggle and the interaction with the rest of
// the application.
class RecentItemsPane : private RecentItemsHost
{
public:
	// resizedCallback is invoked when the pane is resized, with the new width of the pane.
	RecentItemsPane(RecentItemsPaneView *view, BrowserWindow *browser, AppServices *appServices,
		IconFetcher *iconFetcher, std::function<void(int newWidth)> resizedCallback);
	~RecentItemsPane();

private:
	static HWND CreateTreeView(HWND parent);

	// RecentItemsHost
	void NavigateInActiveTab(const RecentTreeViewNode *node) override;
	void OpenLocation(const RecentTreeViewNode *node, bool isCtrlKeyDown,
		bool isShiftKeyDown) override;
	void ShowContextMenu(const RecentTreeViewNode *node,
		const std::vector<RecentItemsContextMenu::Action> &actions, const POINT &ptScreen) override;
	ClipboardStore *GetClipboardStore() override;

	std::optional<PidlAbsolute> MaybeGetPidlForNode(const RecentTreeViewNode *node) const;

	void BuildTree();
	void ExpandAllNodes(TreeViewNode *node);
	void UpdateTreeColors();
	void OnThemeUpdated(Theme newTheme);
	void OnModeChanged(RecentItemsPaneMode mode);
	void OnShowFilesChanged(bool showFiles);

	RecentItemsPaneView *const m_view;
	BrowserWindow *const m_browser;
	AppServices *const m_appServices;
	IconFetcher *const m_iconFetcher;
	RecentItemsPaneMode m_mode;
	bool m_showFiles;

	std::unique_ptr<RecentItemsIconManager> m_iconManager;
	std::unique_ptr<RecentTreeViewAdapter> m_adapter;
	std::unique_ptr<RecentItemsPaneToolbar> m_toolbar;
	std::unique_ptr<DebugRecentItemsDataSource> m_dataSource;
	TreeView m_treeView;
	RecentItemsTreeDelegate m_delegate;
	MainFontSetter m_fontSetter;

	std::vector<boost::signals2::scoped_connection> m_connections;
};
