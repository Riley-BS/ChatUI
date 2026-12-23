#pragma once

#include <string>

#include "main.hpp"
#include "UnityEngine/GameObject.hpp"

struct ChatObject {
    std::string Text;
    UnityEngine::GameObject* GameObject;
};