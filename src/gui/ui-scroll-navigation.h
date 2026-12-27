#pragma once

struct GLFWwindow;

// Queue navigation for the topmost hovered scroll area on the next UI pass.
bool uiQueueScrollNavigation(GLFWwindow* win, int key, int mods);
