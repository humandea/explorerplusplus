// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#include "stdafx.h"
#include "RecentItemsPane.h"
#include "AppServices.h"
#include "BrowserPane.h"
#include "BrowserWindow.h"
#include "Config.h"
#include "DebugRecentItemsDataSource.h"
#include "LabelEditHandler.h"
#include "NavigationHelper.h"
#include "PlatformContext.h"
#include "PopupMenuView.h"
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

#ifdef _DEBUG
	// The dummy data source is only compiled into debug builds, so it's only used here.
	m_dataSource = std::make_unique<DebugRecentItemsDataSource>();
#endif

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
			| TVS_INFOTIP | TVS_DISABLEDRAGDROP,
		0, 0, 0, 0, parent, nullptr, GetModuleHandle(nullptr), nullptr);
	CHECK(hwnd);

	return hwnd;
}

void RecentItemsPane::BuildTree()
{
#ifdef _DEBUG
	if (!m_dataSource)
	{
		return;
	}

	// Rebuilding the tree can change the selection as a side effect, which shouldn't result in a
	// navigation.
	m_delegate.SetNavigationSuppressed(true);

	auto items = m_dataSource->GetItems();

	if (!m_showFiles)
	{
		std::erase_if(items,
			[](const RecentItem &item) { return item.GetKind() == RecentItem::Kind::File; });
	}

	auto roots = RecentTreeBuilder::Build(items);
	m_adapter->Reset(roots, m_iconManager.get());

	// The tree starts fully expanded.
	ExpandAllNodes(m_adapter->GetRoot());

	m_delegate.SetNavigationSuppressed(false);
#endif
}

void RecentItemsPane::ExpandAllNodes(TreeViewNode *node)
{
	for (const auto &child : node->GetChildren())
	{
		m_treeView.ExpandNode(child.get());
		ExpandAllNodes(child.get());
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

	// The data source associated with the mode will be switched when the real data sources are
	// connected. For now, the mode is only tracked.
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
