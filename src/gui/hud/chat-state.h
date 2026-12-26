#pragma once

// Chat message/bubble state owned by chat-bubble.h. Kept header-light so
// Player.h can carry ActorChatState without pulling the HUD rendering and
// configuration declarations into every Player consumer.
#include <string>
#include <deque>

struct ChatMessage {
    std::string text;
    std::string senderName;
    float durationTicks;
    float ageTicks;
};

struct ActorChatState {
    std::deque<ChatMessage> activeMessages;
    static constexpr int MAX_BUBBLES = 3;
};
