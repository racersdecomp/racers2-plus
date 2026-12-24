// PLUS: damage on a figure's skin (Berg, the dinosaurs): where a shard has been knocked off, the skin caves in, until
// the repair lane brings the shard back. Drawing only, and this unit's data is outside netplay's snapshots.
#ifndef PLUS_DENTS_H
#define PLUS_DENTS_H

class cRenderSkin;

namespace Dents
{
// Poses the skin as ProcessBlendVertices and UpdateModel do, with the parts of the shards in p_lost (a bit each) caved
// in and darkened. 0: nothing was done, for the skin is whole and was never otherwise.
int Skin(cRenderSkin* p_skin, unsigned int p_lost);
void Forget(); // when figures are loaded: what was known of the old ones' skins no longer holds
} // namespace Dents

#endif
