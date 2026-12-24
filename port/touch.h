// On-screen controls (WEB.md "Touch"). The page around the browser build draws them; the game says which set it needs and asks what
// is held each time it reads its devices. What is held ends in the controller's cControlData, as keys and pads do: that is all the
// simulation sees. Elsewhere, and in scripted runs, nobody touches anything.
// PLUS: whose controller it is says m_PlusUser (port/input.h): the first player's, netplay's own record among them, and the menus'.
#ifndef PORT_TOUCH_H
#define PORT_TOUCH_H

class cController;

namespace Touch
{
void Apply(cController* p_controller); // what is held, on top of what its devices have given
int Shown();                           // PLUS: 1: the controls are on the screen (the hints have their signs); 2: and on the picture
// Pause was touched. It waits until the game asks: in slow frames a tap is over before the pause's turn, and through the racer's data, which
// is played back later, it came once more after the pause.
float Climb(); // of the steering thumb, up is 1 (Plus Plane.cpp)
int Pause();
} // namespace Touch

#endif // PORT_TOUCH_H
