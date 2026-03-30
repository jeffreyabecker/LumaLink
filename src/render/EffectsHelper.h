#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <utility>

#include "render/PaletteDomainCompat.h"
#include "colors/palette/Sampling.h"
#include "render/BaseEffect.h"
#include "render/RuntimePaletteTypes.h"
#include "render/effects/PixelViewSampler.h"
#include "render/effects/BackgroundColorSampler.h"
#include "render/effects/BackgroundMode.h"
#include "render/effects/Waveform.h"
#include "render/effects/TravelMode.h"
#include "render/effects/WrapMode.h"
#include "render/effects/BlendMode.h"
#include "render/effects/FixedPoint.h"
#include "render/effects/TravelBlendState.h"
#include "render/effects/ApplySettings.h"
#include "render/effects/DynamicSettingsApplicator.h"
