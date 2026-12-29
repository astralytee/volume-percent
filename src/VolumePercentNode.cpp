#include "VolumePercentNode.hpp"
#include "VolumeValueLogic.hpp"

#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/PauseLayer.hpp>
#include <Geode/binding/Slider.hpp>
#include <Geode/binding/SliderThumb.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/utils/Keyboard.hpp>

#include <fmt/format.h>

using namespace geode::prelude;

namespace nvc {

namespace {
constexpr CCSize kHitSize{84.0f, 14.0f};
constexpr CCSize kInputSize{46.0f, 14.0f};
constexpr float kVerticalOffset = 20.5f;
constexpr float kFontScale = 0.35f;
} // namespace

VolumePercentNode* VolumePercentNode::create(VolumeKind kind, PauseLayer* pauseLayer, Slider* slider) {
    auto* ret = new VolumePercentNode();
    if (ret->init(kind, pauseLayer, slider)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool VolumePercentNode::init(VolumeKind kind, PauseLayer* pauseLayer, Slider* slider) {
    if (!CCNode::init()) {
        return false;
    }

    if (!pauseLayer || !slider) {
        return false;
    }

    m_kind = kind;
    m_pauseLayer = pauseLayer;
    m_slider = slider;

    this->setContentSize(kHitSize);
    this->setAnchorPoint({0.5f, 0.5f});
    this->ignoreAnchorPointForPosition(false);
    this->updatePositionFromSlider();

    // Display mode: clickable vanilla bitmap label centered above the slider.
    auto* hitContainer = CCNodeRGBA::create();
    if (!hitContainer) {
        return false;
    }
    hitContainer->setContentSize(kHitSize);
    hitContainer->setCascadeColorEnabled(true);
    hitContainer->setCascadeOpacityEnabled(true);

    m_label = CCLabelBMFont::create("", "bigFont.fnt");
    if (!m_label) {
        return false;
    }
    m_label->setID("percentage-label");
    m_label->setScale(kFontScale);
    m_label->setAnchorPoint({0.5f, 0.5f});
    m_label->setPosition(kHitSize * 0.5f);
    hitContainer->addChild(m_label);

    m_labelButton = CCMenuItemSpriteExtra::create(
        hitContainer,
        this,
        menu_selector(VolumePercentNode::onLabelClicked)
    );
    if (!m_labelButton) {
        return false;
    }
    m_labelButton->setID("percentage-button");
    m_labelButton->m_scaleMultiplier = 1.06f;
    m_labelButton->setPosition(kHitSize * 0.5f);

    m_menu = CCMenu::create();
    if (!m_menu) {
        return false;
    }
    m_menu->setID("percentage-menu");
    m_menu->ignoreAnchorPointForPosition(false);
    m_menu->setAnchorPoint({0.5f, 0.5f});
    m_menu->setContentSize(kHitSize);
    m_menu->setPosition(kHitSize * 0.5f);
    m_menu->addChild(m_labelButton);
    this->addChild(m_menu);

    // Edit mode: compact vanilla-styled text input replacing the label while active.
    m_input = TextInput::create(kInputSize, "", "bigFont.fnt");
    if (!m_input) {
        return false;
    }
    m_input->setID("percentage-input");
    m_input->setAnchorPoint({0.5f, 0.5f});
    m_input->setPosition(kHitSize * 0.5f);
    m_input->setFontScale(kFontScale);
    m_input->setPadding({3.0f, 1.5f});
    m_input->setAlignment(Label::Alignment::Center);
    if (auto* bg = m_input->getBGSprite()) {
        bg->setScaleMultiplier(0.25f);
    }
    m_input->setFilter(std::string(kVolumeInputFilter));
    m_input->setNumericMode(true);
    m_input->setMaxCharCount(4);
    m_input->setVisible(false);
    m_input->setEnabled(false);

    m_input->setEnterCallback([this](std::string const&) {
        if (m_editing) {
            this->commitEdit();
        }
    });
    m_input->setFocusCallback([this](TextInput::FocusState state) {
        if (state == TextInput::FocusState::Unfocused && m_editing) {
            this->cancelEdit();
        }
    });

    this->addChild(m_input);
    this->syncFromAudio();
    return true;
}

void VolumePercentNode::onExit() {
    if (m_editing) {
        this->exitEditModeVisuals();
    }
    CCNode::onExit();
}

char const* VolumePercentNode::kindLabel() const noexcept {
    return m_kind == VolumeKind::Music ? "Music" : "SFX";
}

int VolumePercentNode::currentPercent() const {
    if (auto* fmod = FMODAudioEngine::get()) {
        float vol = m_kind == VolumeKind::Music ? fmod->m_musicVolume : fmod->m_sfxVolume;
        return percentFromVolume(vol);
    }
    if (m_slider) {
        return percentFromVolume(m_slider->getValue());
    }
    return 100;
}

void VolumePercentNode::updatePositionFromSlider() {
    if (!m_slider) {
        return;
    }
    this->setPosition(m_slider->getPosition() + CCPoint{0.0f, kVerticalOffset});
}

void VolumePercentNode::syncFromAudio() {
    if (!m_label) {
        return;
    }
    int pct = this->currentPercent();
    std::string text = formatVolumePercent(this->kindLabel(), pct);
    if (text != m_lastRenderedText) {
        m_lastRenderedText = std::move(text);
        m_label->setString(m_lastRenderedText.c_str());
    }
}

void VolumePercentNode::onSliderDragged() {
    if (m_applyingManual) {
        return;
    }
    if (m_editing) {
        this->exitEditModeVisuals();
    }
    this->updatePositionFromSlider();
    this->syncFromAudio();
}

void VolumePercentNode::onLabelClicked(CCObject*) {
    this->enterEditMode();
}

void VolumePercentNode::enterEditMode() {
    if (m_editing || !m_pauseLayer || !m_slider || !m_input || !m_menu || !m_labelButton) {
        return;
    }

    m_previousPercent = this->currentPercent();
    m_editing = true;

    m_menu->setVisible(false);
    m_labelButton->setEnabled(false);

    m_input->setVisible(true);
    m_input->setEnabled(true);
    m_input->setString(fmt::format("{}", m_previousPercent), false);
    m_input->focus();
    m_input->setSelection(0, -1);

    // Intercept Enter and Escape only while editing so PauseLayer shortcuts and quit do not fire.
    m_keyListener = KeyboardInputEvent().listen([this](KeyboardInputData& data) -> ListenerResult {
        if (!m_editing) {
            return ListenerResult::Propagate;
        }
        if (data.key == KEY_Enter || data.key == KEY_NumEnter) {
            if (data.action != KeyboardInputData::Action::Release) {
                this->commitEdit();
            }
            return ListenerResult::Stop;
        }
        if (data.key == KEY_Escape) {
            if (data.action != KeyboardInputData::Action::Release) {
                this->cancelEdit();
            }
            return ListenerResult::Stop;
        }
        return ListenerResult::Propagate;
    }, -100);
}

void VolumePercentNode::exitEditModeVisuals() {
    // Clear editing flag before unfocusing to prevent FocusState::Unfocused re-entrancy.
    m_editing = false;
    m_keyListener.destroy();

    if (m_input) {
        m_input->unfocus();
        m_input->setEnabled(false);
        m_input->setVisible(false);
    }
    if (m_labelButton) {
        m_labelButton->setEnabled(true);
    }
    if (m_menu) {
        m_menu->setVisible(true);
    }
}

void VolumePercentNode::commitEdit() {
    if (!m_editing) {
        return;
    }

    std::string raw = m_input ? m_input->getString() : std::string{};
    this->exitEditModeVisuals();

    if (auto parsed = parseAndClampVolumeInput(raw); parsed.has_value()) {
        this->applyPercent(*parsed);
    } else {
        this->syncFromAudio();
    }
}

void VolumePercentNode::cancelEdit() {
    if (!m_editing) {
        return;
    }
    this->exitEditModeVisuals();
    this->syncFromAudio();
}

void VolumePercentNode::applyPercent(int percent) {
    if (!m_pauseLayer || !m_slider) {
        return;
    }

    int clamped = std::clamp(percent, 0, 100);
    float volume = volumeFromPercent(clamped);

    m_applyingManual = true;
    m_slider->setValue(volume);
    if (m_kind == VolumeKind::Music) {
        m_pauseLayer->musicSliderChanged(m_slider->getThumb());
    } else {
        m_pauseLayer->sfxSliderChanged(m_slider->getThumb());
    }

    auto* fmod = FMODAudioEngine::get();
    if (clamped > 0 && clamped < 3 && fmod) {
        // Vanilla slider callbacks mute values below 0.03f; preserve exact 1% and 2% manual entries.
        if (m_kind == VolumeKind::Music) {
            fmod->setBackgroundMusicVolume(volume);
        } else {
            fmod->setEffectsVolume(volume);
            if (fmod->m_unkChannel) {
                fmod->m_unkChannel->setVolume(volume);
            }
        }
        m_slider->setValue(volume);
    }

    if (auto* gm = GameManager::sharedState(); gm && fmod) {
        gm->m_bgVolume = fmod->m_musicVolume;
        gm->m_sfxVolume = fmod->m_sfxVolume;
    }
    m_applyingManual = false;

    this->syncFromAudio();
}

} // namespace nvc
