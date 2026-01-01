/*****************************************************************************
 * Copyright (c) 2014-2025 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

// Libretro stubs for UI functions that are not available in the libretro build

#include <openrct2-ui/input/ShortcutManager.h>
#include <openrct2-ui/interface/InGameConsole.h>
#include <openrct2/Context.h>

namespace OpenRCT2::Ui
{
    // Stub ShortcutManager - requires IPlatformEnvironment
    static ShortcutManager* g_shortcutManager = nullptr;

    ShortcutManager& GetShortcutManager()
    {
        if (g_shortcutManager == nullptr)
        {
            // Create with the platform environment from context
            auto& env = GetContext()->GetPlatformEnvironment();
            g_shortcutManager = new ShortcutManager(env);
        }
        return *g_shortcutManager;
    }

    // Stub InGameConsole
    static InGameConsole g_inGameConsole;

    InGameConsole& GetInGameConsole()
    {
        return g_inGameConsole;
    }

} // namespace OpenRCT2::Ui
