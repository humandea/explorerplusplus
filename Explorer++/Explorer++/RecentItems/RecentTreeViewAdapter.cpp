// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#include "stdafx.h"
#include "RecentTreeViewAdapter.h"
#include "RecentItemsIconManager.h"
#include "RecentTreeNode.h"
#include "RecentTreeViewNode.h"

void RecentTreeViewAdapter::Reset(const std::vector<std::unique_ptr<RecentTreeNode>> &roots,
	RecentItemsIconManager *iconManager)
{
	// Remove any existing nodes first. The child pointers are copied here, since removing a node
	// will modify the collection the nodes belong to.
	std::vector<TreeViewNode *> children;

	for (const auto &child : GetRoot()->GetChildren())
	{
		children.push_back(child.get());
	}

	for (auto *child : children)
	{
		RemoveNode(child);
	}

	m_recentTreeNodeMap.clear();

	for (const auto &root : roots)
	{
		AddRecentTreeNodes(root.get(), nullptr, iconManager);
	}
}

void RecentTreeViewAdapter::AddRecentTreeNodes(const RecentTreeNode *recentTreeNode,
	RecentTreeViewNode *parentNode, RecentItemsIconManager *iconManager)
{
	const RecentItem *item = recentTreeNode->GetItem();
	std::optional<RecentItem> optionalItem;

	if (item)
	{
		optionalItem = *item;
	}

	auto kind = item ? item->GetKind() : RecentItem::Kind::Folder;
	auto &path = recentTreeNode->GetFullPath();

	// A default icon index is used initially. If the actual icon for the item isn't cached, it
	// will be retrieved in the background and the node will be updated once it's available.
	auto cachedIconIndex = iconManager->MaybeGetCachedIconIndex(path, kind);
	int iconIndex = cachedIconIndex ? *cachedIconIndex : iconManager->GetDefaultIconIndex(kind);

	auto node = std::make_unique<RecentTreeViewNode>(std::move(optionalItem),
		recentTreeNode->GetName(), path, recentTreeNode->GetRank(), iconIndex);

	if (!cachedIconIndex)
	{
		iconManager->GetIconIndexForPath(path, kind,
			[weakNode = node->GetWeakPtr()](int updatedIconIndex)
			{
				if (!weakNode)
				{
					return;
				}

				weakNode->SetIconIndex(updatedIconIndex);
			});
	}

	auto *rawNode = static_cast<RecentTreeViewNode *>(
		AddNode(parentNode ? parentNode : GetRoot(), std::move(node)));
	m_recentTreeNodeMap.emplace(recentTreeNode, rawNode);

	for (const auto &child : recentTreeNode->GetChildren())
	{
		AddRecentTreeNodes(child.get(), rawNode, iconManager);
	}
}

RecentTreeViewNode *RecentTreeViewAdapter::MaybeGetNodeForRecentTreeNode(
	const RecentTreeNode *recentTreeNode) const
{
	auto itr = m_recentTreeNodeMap.find(recentTreeNode);

	if (itr == m_recentTreeNodeMap.end())
	{
		return nullptr;
	}

	return itr->second;
}

std::weak_ordering RecentTreeViewAdapter::CompareNodes(const TreeViewNode *first,
	const TreeViewNode *second) const
{
	// All nodes in this adapter are RecentTreeViewNode instances (the root node is never passed
	// here).
	auto *firstNode = static_cast<const RecentTreeViewNode *>(first);
	auto *secondNode = static_cast<const RecentTreeViewNode *>(second);

	// The siblings in the tree built by RecentTreeBuilder are already ordered by rank, so the
	// existing order simply has to be preserved here.
	return firstNode->GetRank() <=> secondNode->GetRank();
}
