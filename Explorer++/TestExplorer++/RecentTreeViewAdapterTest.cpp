// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#include "pch.h"
#include "RecentItems/RecentTreeViewAdapter.h"
#include "IconFetcherFake.h"
#include "RecentItems/DebugRecentItemsDataSource.h"
#include "RecentItems/RecentItem.h"
#include "RecentItems/RecentItemsIconManager.h"
#include "RecentItems/RecentTreeBuilder.h"
#include "RecentItems/RecentTreeViewNode.h"
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <memory>
#include <string>
#include <vector>

using namespace testing;

// The debug data source (and its associated status checker) are only compiled into debug builds.
#ifdef _DEBUG

namespace
{

const RecentTreeViewNode *FindNode(const TreeViewNode *parentNode, const std::wstring &fullPath)
{
	for (const auto &child : parentNode->GetChildren())
	{
		auto *recentNode = static_cast<const RecentTreeViewNode *>(child.get());

		if (_wcsicmp(recentNode->GetFullPath().c_str(), fullPath.c_str()) == 0)
		{
			return recentNode;
		}

		const RecentTreeViewNode *node = FindNode(recentNode, fullPath);

		if (node)
		{
			return node;
		}
	}

	return nullptr;
}

std::vector<std::wstring> GetChildNames(const TreeViewNode *parentNode)
{
	std::vector<std::wstring> names;

	for (const auto &child : parentNode->GetChildren())
	{
		names.push_back(child->GetText());
	}

	return names;
}

class RecentTreeViewAdapterTest : public Test
{
protected:
	RecentTreeViewAdapterTest() : m_iconManager(&m_iconFetcher, 16, 16)
	{
	}

	void BuildTree()
	{
		DebugRecentItemsDataSource dataSource;
		auto roots = RecentTreeBuilder::Build(dataSource.GetItems(), &m_pathStatusChecker);
		m_adapter.Reset(roots, &m_iconManager);
	}

	IconFetcherFake m_iconFetcher;
	DebugPathStatusChecker m_pathStatusChecker;
	RecentItemsIconManager m_iconManager;
	RecentTreeViewAdapter m_adapter;
};

}

TEST_F(RecentTreeViewAdapterTest, NodesAreCreatedFromBuilderTree)
{
	BuildTree();

	// A tracked node should show the item name, with the full path as the secondary text.
	const RecentTreeViewNode *uiNode = FindNode(m_adapter.GetRoot(), L"C:\\Projects\\App\\src\\ui");
	ASSERT_NE(uiNode, nullptr);
	EXPECT_EQ(uiNode->GetText(), L"ui");
	ASSERT_TRUE(uiNode->MaybeGetSecondaryText());
	EXPECT_EQ(*uiNode->MaybeGetSecondaryText(), L"C:\\Projects\\App\\src\\ui");
	EXPECT_EQ(*uiNode->MaybeGetTooltipText(), L"C:\\Projects\\App\\src\\ui");
	EXPECT_FALSE(uiNode->IsFile());
	ASSERT_NE(uiNode->GetItem(), nullptr);
	EXPECT_EQ(uiNode->GetItem()->GetKind(), RecentItem::Kind::Folder);
	EXPECT_FALSE(uiNode->CanRename());
	EXPECT_FALSE(uiNode->CanRemove());

	// A file node should be identified as a file.
	const RecentTreeViewNode *fileNode =
		FindNode(m_adapter.GetRoot(), L"C:\\Projects\\App\\src\\ui\\main.cpp");
	ASSERT_NE(fileNode, nullptr);
	EXPECT_TRUE(fileNode->IsFile());
	ASSERT_NE(fileNode->GetItem(), nullptr);
	EXPECT_EQ(fileNode->GetItem()->GetKind(), RecentItem::Kind::File);

	// A chain node should show only the gap, in the smaller font (indicated by an empty secondary
	// text value).
	const RecentTreeViewNode *testsChainNode =
		FindNode(m_adapter.GetRoot(), L"C:\\Projects\\App\\tests");
	ASSERT_NE(testsChainNode, nullptr);
	EXPECT_EQ(testsChainNode->GetText(), L"tests");
	ASSERT_TRUE(testsChainNode->MaybeGetSecondaryText());
	EXPECT_TRUE(testsChainNode->MaybeGetSecondaryText()->empty());
	EXPECT_EQ(testsChainNode->GetItem(), nullptr);
	EXPECT_EQ(*testsChainNode->MaybeGetTooltipText(), L"C:\\Projects\\App\\tests");
}

TEST_F(RecentTreeViewAdapterTest, SiblingsAreOrderedByRank)
{
	BuildTree();

	// The children of C:\Tools should be ordered by rank (i.e. the order in the source list).
	const RecentTreeViewNode *toolsNode = FindNode(m_adapter.GetRoot(), L"C:\\Tools");
	ASSERT_NE(toolsNode, nullptr);
	EXPECT_THAT(GetChildNames(toolsNode),
		ElementsAre(L"archives", L"logs", L"notes.txt", L"build"));
}

TEST_F(RecentTreeViewAdapterTest, ResetReplacesExistingNodes)
{
	BuildTree();
	BuildTree();

	// Rebuilding shouldn't result in any duplicate nodes.
	const RecentTreeViewNode *srcNode = FindNode(m_adapter.GetRoot(), L"C:\\Projects\\App\\src");
	ASSERT_NE(srcNode, nullptr);
	EXPECT_THAT(GetChildNames(srcNode), ElementsAre(L"ui"));

	const RecentTreeViewNode *uiNode = FindNode(m_adapter.GetRoot(), L"C:\\Projects\\App\\src\\ui");
	ASSERT_NE(uiNode, nullptr);
	EXPECT_THAT(GetChildNames(uiNode), ElementsAre(L"main.cpp", L"widgets", L"themes", L"main.h"));
}

#endif
