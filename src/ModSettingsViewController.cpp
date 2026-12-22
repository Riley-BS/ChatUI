#include "ModSettingsViewController.hpp"

#include "HMUI/ViewController.hpp"
#include "HMUI/Touchable.hpp"
#include "HMUI/InputFieldView.hpp"
#include "bsml/shared/BSML.hpp"

#include "logging.hpp"
#include "ModConfig.hpp"

#include <array>
#include <initializer_list>
#include <string_view>
#include <utility>

using namespace BSML;
using namespace UnityEngine;
using namespace UnityEngine::UI;
using namespace HMUI;

namespace {

std::array<std::string_view, 3> kPlatformOptions = {"Twitch", "YouTube", "TikTok"};

void AddCharacterButtons(Transform* rowParent, InputFieldView* input, std::initializer_list<std::pair<char const*, char>> characters) {
    for (auto const& entry : characters) {
        auto button = BSML::Lite::CreateUIButton(rowParent, "", UnityEngine::Vector2(0.0f, 0.0f), UnityEngine::Vector2(4.0f, 8.0f), [input, character = entry.second] {
            input->KeyboardKeyPressed(character);
            input->UpdateClearButton();
        });
        BSML::Lite::AddHoverHint(button->get_gameObject(), entry.first);
        LayoutElement* layoutElement = button->GetComponent<LayoutElement*>();
        layoutElement->set_minWidth(4.0f);
    }
}

Transform* CreateInputRow(Transform* parent) {
    auto layout = BSML::Lite::CreateHorizontalLayoutGroup(parent);
    layout->GetComponent<LayoutElement*>()->set_preferredWidth(90.0f);
    layout->set_childControlWidth(true);
    return layout->get_transform();
}

}

void DidActivate(ViewController* self, bool firstActivation, bool addedToHierarchy, bool screenSystemEnabling) {
    if(firstActivation) {
        self->get_gameObject()->AddComponent<Touchable*>();

        GameObject* container = BSML::Lite::CreateScrollableSettingsContainer(self->get_transform());
        Transform* parent = container->get_transform();

        AddConfigValueDropdownString(parent, getModConfig().Platform, kPlatformOptions);

        Transform* channelRow = CreateInputRow(parent);
        auto channelSetting = AddConfigValueInputString(channelRow, getModConfig().Channel);
        AddCharacterButtons(channelRow, channelSetting, {{"Adds an underscore", '_'}});

        Transform* youtubeRow = CreateInputRow(parent);
        auto youtubeSetting = AddConfigValueInputString(youtubeRow, getModConfig().YouTubeVideo);
        AddCharacterButtons(youtubeRow, youtubeSetting, {{"Adds an underscore", '_'}, {"Adds a dot", '.'}, {"Adds a slash", '/'}, {"Adds a colon", ':'}});

        Transform* tiktokRow = CreateInputRow(parent);
        auto tiktokSetting = AddConfigValueInputString(tiktokRow, getModConfig().TikTokBridge);
        AddCharacterButtons(tiktokRow, tiktokSetting, {{"Adds a dot", '.'}, {"Adds a colon", ':'}});

        AddConfigValueToggle(parent, getModConfig().ShowEventMessages);

        AddConfigValueIncrementVector3(parent, getModConfig().PositionMenu, 2, 0.05f);
        AddConfigValueIncrementVector3(parent, getModConfig().RotationMenu, 0, 1.0f);
        AddConfigValueIncrementVector2(parent, getModConfig().SizeMenu, 0, 1.0f);

        AddConfigValueToggle(parent, getModConfig().ForceGame);

        AddConfigValueIncrementVector3(parent, getModConfig().PositionGame, 2, 0.05f);
        AddConfigValueIncrementVector3(parent, getModConfig().RotationGame, 0, 1.0f);
        AddConfigValueIncrementVector2(parent, getModConfig().SizeGame, 0, 1.0f);
    }
}
