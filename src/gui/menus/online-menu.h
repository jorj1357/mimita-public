#pragma once
// Rule: R-COMMUNITY-PRESET-01 (categorized community preset selection).
#include <GLFW/glfw3.h>
#include <string>

struct OnlineMenuResult
{
    bool startSandbox = false;
    bool startTimeTrials = false;
    bool startPractice = false;
    bool startDuel = false;
    bool startServer = false;
    std::string serverPresetId;
    bool stopServer = false;
    bool connectToServer = false;
    std::string roomCode;
    bool passwordProtected = false;
    std::string serverName;
    std::string mapName;
    bool goBack = false;
};

OnlineMenuResult drawOnlineMenu(GLFWwindow* win);
void onlineMenuSetActive(bool active);
void onlineMenuSetServerRunning(bool running);
void onlineMenuSetServerCode(const std::string& code);
const std::string& onlineMenuGetServerCode();
void onlineMenuHandleChar(unsigned int codepoint);
void onlineMenuHandleKey(int key, int action);
