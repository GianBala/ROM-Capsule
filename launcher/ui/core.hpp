#pragma once
// Os headers do núcleo (C11) vistos do C++: os de launcher/core não têm extern "C", e é aqui, num lugar só, que se resolve.
extern "C" {
#include "../core/assets.h"
#include "../core/catalog.h"
#include "../core/hash.h"
#include "../core/pack.h"
#include "../core/paths.h"
#include "../core/pkmview.h"
#include "../core/pkmfront.h"
#include "../core/plat.h"
#include "../core/romid.h"
#include "../core/saves.h"
#include "../core/shortcut.h"
#include "../core/spawn.h"
#include "../core/state.h"
#include "../core/stubs.h"
#include "../core/transfer.h"
}
