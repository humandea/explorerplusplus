// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#pragma once

#include "TreeViewAdapter.h"
#include <memory>
#include <unordered_map>
#include <vector>

class RecentItemsIconManager;
class RecentTreeNode;
class RecentTreeViewNode;

// Bridges the tree built by RecentTreeBuilder and a TreeView instance. The tree can be rebuilt
// from a full set of builder nodes via Reset().
class RecentTreeViewAdapter : public TreeViewAdapter
{
public:
	// Replaces the current set of nodes with the nodes produced by RecentTreeBuilder. Icons are
	// retrieved via iconManager; nodes are updated as their icons become available.
	void Reset(const std::vector<std::unique_ptr<RecentTreeNode>> &roots,
		RecentItemsIconManager *iconManager);

	RecentTreeViewNode *MaybeGetNodeForRecentTreeNode(const RecentTreeNode *recentTreeNode) const;

protected:
	std::weak_ordering CompareNodes(const TreeViewNode *first,
		const TreeViewNode *second) const override;

private:
	void AddRecentTreeNodes(const RecentTreeNode *recentTreeNode, RecentTreeViewNode *parentNode,
		RecentItemsIconManager *iconManager);

	std::unordered_map<const RecentTreeNode *, RecentTreeViewNode *> m_recentTreeNodeMap;
};
