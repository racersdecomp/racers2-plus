// On-screen controls (WEB.md "Touch"). The page around the browser build draws them; the game says which set it needs and asks what
// is held each time it reads its devices. What is held ends in the controller's cControlData, as keys and pads do: that is all the
// simulation sees. Elsewhere, and in scripted runs, nobody touches anything.
// Under port/, not src/: racers2-plus rolls the variables of the units under src/ back, and these must stay.
#ifndef PORT_TOUCH_H
#define PORT_TOUCH_H

class cController;

namespace Touch
{
enum eRole { eRole_None, eRole_Driver /* the first player's car */, eRole_Menus };
void Attach(cController* p_controller, eRole p_role);
void Apply(cController* p_controller); // what is held, on top of what its devices have given
// Pause was touched. It waits until the game asks: in slow frames a tap is over before the pause's turn, and through the racer's data, which
// is played back later, it came once more after the pause.
int Pause();
} // namespace Touch

#endif // PORT_TOUCH_H
