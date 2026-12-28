// R-GUI-SOCIAL-01 / docs/specs/gui/guiv2.md
// Renders the Friends menu: live player/friend counts, Discord link/privacy
// controls, merged MiMITA/Discord friends and JOIN actions. Does not own
// networking or admission; JOIN enters the shared social join path.
#pragma once
#include <GLFW/glfw3.h>

struct FriendsMenuResult
{
    bool goBack = false;
};

FriendsMenuResult drawFriendsMenu(GLFWwindow* win);
