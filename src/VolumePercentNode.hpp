#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/TextInput.hpp>

#include <string>

namespace nvc {

enum class VolumeKind {
    Music,
    SFX,
};

class VolumePercentNode : public cocos2d::CCNode {
public:
    static VolumePercentNode* create(VolumeKind kind, PauseLayer* pauseLayer, Slider* slider);

    bool init(VolumeKind kind, PauseLayer* pauseLayer, Slider* slider);
    void onExit() override;

    void syncFromAudio();
    void updatePositionFromSlider();
    void onSliderDragged();

    void enterEditMode();
    void commitEdit();
    void cancelEdit();

    bool isEditing() const noexcept { return m_editing; }
    int currentPercent() const;
    cocos2d::CCLabelBMFont* getLabel() const noexcept { return m_label; }
    geode::TextInput* getInput() const noexcept { return m_input; }
    CCMenuItemSpriteExtra* getLabelButton() const noexcept { return m_labelButton; }

private:
    void onLabelClicked(cocos2d::CCObject* sender);
    void exitEditModeVisuals();
    void applyPercent(int percent);
    char const* kindLabel() const noexcept;

    VolumeKind m_kind = VolumeKind::Music;
    PauseLayer* m_pauseLayer = nullptr;
    Slider* m_slider = nullptr;

    cocos2d::CCMenu* m_menu = nullptr;
    CCMenuItemSpriteExtra* m_labelButton = nullptr;
    cocos2d::CCLabelBMFont* m_label = nullptr;
    geode::TextInput* m_input = nullptr;

    geode::ListenerHandle m_keyListener;
    int m_previousPercent = 100;
    bool m_editing = false;
    bool m_applyingManual = false;
    std::string m_lastRenderedText;
};

} // namespace nvc
