#pragma once

// What the player chose in the installer (MCMAutoTranslator.ini, [General]).
// Written once on the game thread before the hook and the worker start; only read after that.
namespace mcmat::settings
{
	inline bool translateMCM = true;        // TranslateMCM: the texts inside the MCM pages
	inline bool translateModNames = false;  // TranslateModNames: the mod list on the left of the MCM
}
