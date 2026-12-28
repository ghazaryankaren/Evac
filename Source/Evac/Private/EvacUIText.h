#pragma once

#include "Internationalization/StringTableRegistry.h"

/** The string table with the texts of the UI. */
#define UE_EVAC_UI_TABLE "/Game/Evac/Localization/ST_UI.ST_UI"

/** A text from the string table ST_UI, so it can be changed without code. A missing key shows the table's "missing entry" text. */
#define UE_EVAC_UI_TEXT(Key) LOCTABLE(UE_EVAC_UI_TABLE, Key)
