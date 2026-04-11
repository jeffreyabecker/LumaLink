#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <utility>

#include "colors/palette/Sampling.h"
#include "modules/effects_core/firmware/effects/BackgroundColorSampler.h"
#include "modules/effects_core/firmware/effects/BackgroundMode.h"
#include "modules/effects_core/firmware/effects/BlendMode.h"
#include "modules/effects_core/firmware/effects/DynamicSettingsApplicator.h"
#include "modules/effects_core/firmware/effects/FixedPoint.h"
#include "modules/effects_core/firmware/effects/ApplySettings.h"
#include "modules/effects_core/firmware/effects/PixelViewSampler.h"
#include "modules/effects_core/firmware/effects/TravelBlendState.h"
#include "modules/effects_core/firmware/effects/TravelMode.h"
#include "modules/effects_core/firmware/effects/Waveform.h"
#include "modules/effects_core/firmware/effects/WrapMode.h"
#include "render/BaseEffect.h"
#include "render/PaletteDomainCompat.h"
#include "render/RuntimePaletteTypes.h"
