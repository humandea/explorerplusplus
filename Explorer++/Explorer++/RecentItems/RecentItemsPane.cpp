// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#include "stdafx.h"
#include "RecentItemsPane.h"
#include "AppServices.h"
#include "BrowserPane.h"
#include "BrowserWindow.h"
#include "CompositeRecentItemsDataSource.h"
#include "Config.h"
#include "FileFrequentLocationsDataSource.h"
#include "FileFrequentLocationsModel.h"
#include "FileHistoryDataSource.h"
#include "FileHistoryModel.h"
#include "FileSystemPathStatusChecker.h"
#include "FolderFrequentLocationsDataSource.h"
#include "FolderHistoryDataSource.h"
#include "LabelEditHandler.h"
#include "NavigationHelper.h"
#include "PlatformContext.h"
#include "PopupMenuView.h"
#include "RecentItemsDataSource.h"
#include "RecentItemsIconManager.h"
#include "RecentItemsPaneView.h"
#include "RecentTreeBuilder.h"
#include "RecentTreeViewAdapter.h"
#include "RecentTreeViewNode.h"
#include "ShellBrowser/NavigateParams.h"
#include "ShellBrowser/ShellBrowserImpl.h"
#include "ShellBrowser/ShellNavigationController.h"
#include "ThemeManager.h"
#include "../Helper/ClipboardStore.h"
#include "../Helper/DpiCompatibility.h"
#include "../Helper/ShellHelper.h"

RecentItemsPane::RecentItemsPane(RecentItemsPaneView *view, BrowserWindow *browser,
	AppServices *appServices, IconFetcher *iconFetcher,
	std::function<void(int newWidth)> resizedCallback) :
	m_view(view),
	m_browser(browser),
	m_appServices(appServices),
	m_iconFetcher(iconFetcher),
	m_mode(RecentItemsPaneMode::History),
	m_showFiles(true),
	m_treeView(CreateTreeView(view->GetHWND()),
		appServices->GetPlatformContext()->GetKeyboardState(), LabelEditHandler::CreateForDialog),
	m_delegate(this, appServices->GetResourceLoader()),
	m_fontSetter(m_treeView.GetHWND(), appServices->GetConfig())
{
	auto &dpiCompatibility = DpiCompatibility::GetInstance();
	UINT dpi = dpiCompatibility.GetDpiForWindow(view->GetHWND());
	int iconWidth = dpiCompatibility.GetSystemMetricsForDpi(SM_CXSMICON, dpi);
	int iconHeight = dpiCompatibility.GetSystemMetricsForDpi(SM_CYSMICON, dpi);
	m_iconManager = std::make_unique<RecentItemsIconManager>(iconFetcher, iconWidth, iconHeight);
	m_treeView.SetImageList(m_iconManager->TakeImageList());

	m_treeView.AddExtendedStyles(TVS_EX_DOUBLEBUFFER);

	m_adapter = std::make_unique<RecentTreeViewAdapter>();

	m_toolbar = std::make_unique<RecentItemsPaneToolbar>(view->GetToolbarView(),
		view->GetFileToolbarView(), appServices->GetResourceLoader(), appServices->GetConfig(),
		m_mode, m_showFiles, std::bind_front(&RecentItemsPane::OnModeChanged, this),
		std::bind_front(&RecentItemsPane::OnShowFilesChanged, this));

	m_treeView.SetAdapter(m_adapter.get());
	m_treeView.SetDelegate(&m_delegate);

	m_view->SetTreeView(m_treeView.GetHWND());
	m_view->SetResizedCallback(std::move(resizedCallback));

	UpdateTreeColors();

	m_connections.push_back(m_appServices->GetConfig()->theme.addObserver(
		std::bind_front(&RecentItemsPane::OnThemeUpdated, this)));

	m_pathStatusChecker = std::make_unique<FileSystemPathStatusChecker>(view->GetHWND());
	m_connections.push_back(m_pathStatusChecker->AddStatusChangedObserver(
		std::bind_front(&RecentItemsPane::OnPathStatusesChanged, this)));

	UpdateDataSource();
	BuildTree();
}

RecentItemsPane::~RecentItemsPane() = default;

HWND RecentItemsPane::CreateTreeView(HWND parent)
{
	// The tree view is created directly here, rather than via the CreateTreeView() helper in
	// Helper\Controls.h. That helper sets the system image list on the tree view, while this pane
	// needs to set its own image list (see RecentItemsIconManager).
	//
	// The vertical scroll bar is placed on the left side of the tree view (WS_EX_LEFTSCROLLBAR),
	// so that it sits in between the resize divider at the left edge of the pane and the tree
	// items. That mirrors the folders pane, where the divider at the right edge of the pane sits
	// on the outer side of the tree view's scroll bar.
	HWND hwnd = CreateWindowEx(WS_EX_LEFTSCROLLBAR, WC_TREEVIEW, L"",
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | TVS_SHOWSELALWAYS | TVS_HASBUTTONS | TVS_HASLINES
			| TVS_LINESATROOT | TVS_INFOTIP | TVS_DISABLEDRAGDROP,
		0, 0, 0, 0, parent, nullptr, GetModuleHandle(nullptr), nullptr);
	CHECK(hwnd);

	return hwnd;
}

std::unique_ptr<RecentItemsDataSource> RecentItemsPane::CreateDataSourceForMode(
	RecentItemsPaneMode mode) const
{
	switch (mode)
	{
	case RecentItemsPaneMode::History:
	{
		std::vector<std::unique_ptr<RecentItemsDataSource>> sources;
		sources.push_back(
			std::make_unique<FolderHistoryDataSource>(m_appServices->GetHistoryModel()));
		sources.push_back(
			std::make_unique<FileHistoryDataSource>(m_appServices->GetFileHistoryModel()));
		return std::make_unique<CompositeRecentItemsDataSource>(std::move(sources));
	}

	case RecentItemsPaneMode::FrequentLocations:
	{
		std::vector<std::unique_ptr<RecentItemsDataSource>> sources;
		sources.push_back(std::make_unique<FolderFrequentLocationsDataSource>(
			m_appServices->GetFrequentLocationsModel()));
		sources.push_back(std::make_unique<FileFrequentLocationsDataSource>(
			m_appServices->GetFileFrequentLocationsModel()));
		return std::make_unique<CompositeRecentItemsDataSource>(std::move(sources));
	}

	default:
		LOG(FATAL) << "Recent items pane mode value not found";
		__assume(0);
	}
}

void RecentItemsPane::UpdateDataSource()
{
	// The connections to the previous data source are dropped here, since the previous source is
	// replaced below (and destroyed if nothing else references it).
	m_dataSourceConnections.clear();
	m_dataSource = CreateDataSourceForMode(m_mode);

	m_dataSourceConnections.push_back(m_dataSource->AddChangedObserver(
		std::bind_front(&RecentItemsPane::OnDataSourceChanged, this)));
}

void RecentItemsPane::BuildTree()
{
	// Rebuilding the tree can change the selection as a side effect, which shouldn't result in a
	// navigation.
	m_delegate.SetNavigationSuppressed(true);

	auto items = m_dataSource->GetItems();

	if (!m_showFiles)
	{
		std::erase_if(items,
			[](const RecentItem &item) { return item.GetKind() == RecentItem::Kind::File; });
	}

	// The expansion state and selection are captured before the tree is rebuilt, so that they can
	// be restored afterwards.
	auto expandedPaths = GetExpandedNodePaths();
	auto selectedPath = MaybeGetSelectedNodePath();
	bool firstBuild = m_adapter->GetRoot()->GetChildren().empty();

	auto roots = RecentTreeBuilder::Build(items, m_pathStatusChecker.get());
	m_adapter->Reset(roots, m_iconManager.get());

	if (firstBuild)
	{
		// The tree starts fully expanded.
		ExpandAllNodes(m_adapter->GetRoot());
	}
	else
	{
		RestoreTreeState(roots, expandedPaths, selectedPath);
	}

	m_delegate.SetNavigationSuppressed(false);
}

void RecentItemsPane::ExpandAllNodes(TreeViewNode *node)
{
	for (const auto &child : node->GetChildren())
	{
		m_treeView.ExpandNode(child.get());
		ExpandAllNodes(child.get());
	}
}

std::vector<std::wstring> RecentItemsPane::GetExpandedNodePaths()
{
	std::vector<std::wstring> paths;

	for (const auto *node : m_treeView.GetExpandedNodes())
	{
		// All nodes in the tree are RecentTreeViewNode instances (the root node is never
		// expanded).
		auto *recentNode = static_cast<const RecentTreeViewNode *>(node);
		paths.push_back(recentNode->GetFullPath());
	}

	return paths;
}

std::optional<std::wstring> RecentItemsPane::MaybeGetSelectedNodePath() const
{
	const auto *node = m_treeView.MaybeGetSelectedNode();

	if (!node)
	{
		return std::nullopt;
	}

	return static_cast<const RecentTreeViewNode *>(node)->GetFullPath();
}

void RecentItemsPane::RestoreTreeState(const std::vector<std::unique_ptr<RecentTreeNode>> &roots,
	const std::vector<std::wstring> &expandedPaths, const std::optional<std::wstring> &selectedPath)
{
	for (const auto &root : roots)
	{
		RestoreTreeStateForNode(root.get(), expandedPaths, selectedPath);
	}
}

void RecentItemsPane::RestoreTreeStateForNode(const RecentTreeNode *recentTreeNode,
	const std::vector<std::wstring> &expandedPaths, const std::optional<std::wstring> &selectedPath)
{
	auto *viewNode = m_adapter->MaybeGetNodeForRecentTreeNode(recentTreeNode);

	if (viewNode)
	{
		const auto &path = recentTreeNode->GetFullPath();

		auto expanded = std::any_of(expandedPaths.begin(), expandedPaths.end(),
			[&path](const std::wstring &expandedPath)
			{ return _wcsicmp(expandedPath.c_str(), path.c_str()) == 0; });

		if (expanded && !recentTreeNode->GetChildren().empty())
		{
			m_treeView.ExpandNode(viewNode);
		}

		if (selectedPath && _wcsicmp(selectedPath->c_str(), path.c_str()) == 0)
		{
			m_treeView.SelectNode(viewNode);
		}
	}

	for (const auto &child : recentTreeNode->GetChildren())
	{
		RestoreTreeStateForNode(child.get(), expandedPaths, selectedPath);
	}
}

void RecentItemsPane::UpdateTreeColors()
{
	auto *colorProvider = m_appServices->GetThemeManager()->GetCurrentColorProvider();
	TreeView_SetBkColor(m_treeView.GetHWND(), colorProvider->GetBackgroundColor());
	TreeView_SetTextColor(m_treeView.GetHWND(), colorProvider->GetTextColor());
}

void RecentItemsPane::OnThemeUpdated(Theme newTheme)
{
	UNREFERENCED_PARAMETER(newTheme);

	UpdateTreeColors();
}

void RecentItemsPane::OnModeChanged(RecentItemsPaneMode mode)
{
	m_mode = mode;

	// The tree is rebuilt from the data source associated with the new mode.
	UpdateDataSource();
	BuildTree();
}

void RecentItemsPane::OnDataSourceChanged()
{
	BuildTree();
}

void RecentItemsPane::OnPathStatusesChanged()
{
	// The tree is rebuilt so that items whose paths have been confirmed to be deleted are removed
	// (and items that have come back are added back).
	BuildTree();
}

void RecentItemsPane::OnShowFilesChanged(bool showFiles)
{
	m_showFiles = showFiles;

	BuildTree();
}

void RecentItemsPane::NavigateInActiveTab(const RecentTreeViewNode *node)
{
	auto pidl = MaybeGetPidlForNode(node);

	if (!pidl)
	{
		return;
	}

	auto *shellBrowser =
		m_browser->GetActivePane()->GetTabBar()->GetSelectedTab().GetShellBrowserImpl();

	if (ArePidlsEquivalent(pidl->Raw(), shellBrowser->GetDirectory().Raw()))
	{
		return;
	}

	auto navigateParams = NavigateParams::Normal(pidl->Raw());
	shellBrowser->GetNavigationController()->Navigate(navigateParams);
}

void RecentItemsPane::OpenLocation(const RecentTreeViewNode *node, bool isCtrlKeyDown,
	bool isShiftKeyDown)
{
	auto pidl = MaybeGetPidlForNode(node);

	if (!pidl)
	{
		return;
	}

	m_browser->OpenItem(pidl->Raw(), DetermineOpenDisposition(true, isCtrlKeyDown, isShiftKeyDown));
}

void RecentItemsPane::ShowContextMenu(const RecentTreeViewNode *node,
	const std::vector<RecentItemsContextMenu::Action> &actions, const POINT &ptScreen)
{
	UNREFERENCED_PARAMETER(node);

	PopupMenuView popupMenu(m_browser->GetHWND(), m_browser);
	RecentItemsContextMenu menu(&popupMenu, m_appServices->GetAcceleratorManager(), actions);
	popupMenu.Show(ptScreen);
}

ClipboardStore *RecentItemsPane::GetClipboardStore()
{
	return m_appServices->GetPlatformContext()->GetClipboardStore();
}

std::optional<PidlAbsolute> RecentItemsPane::MaybeGetPidlForNode(
	const RecentTreeViewNode *node) const
{
	if (node->GetItem() && node->GetItem()->GetPidl())
	{
		return *node->GetItem()->GetPidl();
	}

	// Items supplied by the debug data source (and chain nodes) don't have a pidl, so one is
	// derived from the path. This can fail if the path can't be resolved.
	unique_pidl_absolute pidl;
	HRESULT hr = ParseDisplayNameForNavigation(node->GetFullPath(), pidl);

	if (FAILED(hr))
	{
		return std::nullopt;
	}

	return PidlAbsolute(pidl.get());
}
