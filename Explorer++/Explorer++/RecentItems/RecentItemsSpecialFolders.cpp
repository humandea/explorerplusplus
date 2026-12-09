// Copyright (C) Explorer++ Project
// SPDX-License-Identifier: GPL-3.0-only
// See LICENSE in the top level directory

#include "stdafx.h"
#include "RecentItemsSpecialFolders.h"
#include <wil/resource.h>

namespace
{

// The known folders that should be treated as special folders in the recent items pane. These
// are filesystem folders that are commonly visited, but that (unlike the virtual special
// folders) don't have a GUID-style parsing path.
const KNOWNFOLDERID KNOWN_FOLDER_IDS[] = { FOLDERID_Desktop, FOLDERID_Downloads, FOLDERID_Documents,
	FOLDERID_Pictures, FOLDERID_Music, FOLDERID_Videos };

}

SpecialFolderPathSet GetSpecialFolderPaths()
{
	SpecialFolderPathSet specialFolderPaths;

	for (const auto &folderId : KNOWN_FOLDER_IDS)
	{
		wil::unique_cotaskmem_string path;
		HRESULT hr = SHGetKnownFolderPath(folderId, KF_FLAG_DEFAULT, nullptr, &path);

		if (FAILED(hr))
		{
			continue;
		}

		specialFolderPaths.insert(path.get());
	}

	return specialFolderPaths;
}
