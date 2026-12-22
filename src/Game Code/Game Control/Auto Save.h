#ifndef AUTOSAVE_H
#define AUTOSAVE_H

// PLUS: the adventure saves itself (PLUS.md).
namespace AutoSave
{
void Update();      // every frame: saves when the progress has changed, or a save was asked for, in a loaded world
void Request();     // save at the next such frame, changed or not (a race or bonus game has ended)
void NewBaseline(int p_newGame); // an adventure was started (1) or loaded (0): what it opens with needs no save
void Draw();        // the icon, while the full screen's overlays are drawn
} // namespace AutoSave

#endif // AUTOSAVE_H
