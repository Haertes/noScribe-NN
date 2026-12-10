#include "character.h"

namespace aether
{
// Minimax design (see character.h), sorted coefficients 0.0440, 0.1636,
// 0.3298, 0.5141, 0.7013, 0.8946 assigned alternately to the two paths.
const float kHalfbandA0[HalfbandPath::kSections] = {0.0439942801f, 0.3298422579f, 0.7013437885f};
const float kHalfbandA1[HalfbandPath::kSections] = {0.1635977540f, 0.5141490253f, 0.8946040373f};
} // namespace aether
