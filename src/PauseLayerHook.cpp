#include "VolumePercentNode.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>

using namespace geode::prelude;

namespace {

nvc::VolumePercentNode* attachPercentNode(
    nvc::VolumeKind kind,
    PauseLayer* pauseLayer,
    Slider* slider,
    char const* nodeId
) {
    if (!pauseLayer || !slider) {
        return nullptr;
    }

    auto* node = nvc::VolumePercentNode::create(kind, pauseLayer, slider);
    if (!node) {
        return nullptr;
    }

    node->setID(nodeId);

    CCNode* container = slider->getParent();
    if (!container) {
        container = pauseLayer->m_mainLayer
            ? static_cast<CCNode*>(pauseLayer->m_mainLayer)
            : static_cast<CCNode*>(pauseLayer);
    }
    container->addChild(node, slider->getZOrder() + 1);
    return node;
}

} // namespace

class $modify(NumericVolumePauseLayer, PauseLayer) {
    struct Fields {
        nvc::VolumePercentNode* musicNode = nullptr;
        nvc::VolumePercentNode* sfxNode = nullptr;
    };

    static void onModify(auto& self) {
        (void)self.setHookPriorityPost("PauseLayer::customSetup", geode::Priority::Late);
        (void)self.setHookPriorityPost("PauseLayer::musicSliderChanged", geode::Priority::Late);
        (void)self.setHookPriorityPost("PauseLayer::sfxSliderChanged", geode::Priority::Late);
        (void)self.setHookPriorityPost("PauseLayer::volumeChanged", geode::Priority::Late);
    }

    void customSetup() {
        PauseLayer::customSetup();

        auto* fields = m_fields.self();
        fields->musicNode = attachPercentNode(
            nvc::VolumeKind::Music,
            this,
            m_musicSlider,
            "music-volume-percent"_spr
        );
        fields->sfxNode = attachPercentNode(
            nvc::VolumeKind::SFX,
            this,
            m_sfxSlider,
            "sfx-volume-percent"_spr
        );
    }

    void musicSliderChanged(CCObject* sender) {
        PauseLayer::musicSliderChanged(sender);
        if (auto* node = m_fields->musicNode) {
            node->onSliderDragged();
        }
    }

    void sfxSliderChanged(CCObject* sender) {
        PauseLayer::sfxSliderChanged(sender);
        if (auto* node = m_fields->sfxNode) {
            node->onSliderDragged();
        }
    }

    void volumeChanged() {
        PauseLayer::volumeChanged();
        auto* fields = m_fields.self();
        if (fields->musicNode) {
            fields->musicNode->updatePositionFromSlider();
            fields->musicNode->syncFromAudio();
        }
        if (fields->sfxNode) {
            fields->sfxNode->updatePositionFromSlider();
            fields->sfxNode->syncFromAudio();
        }
    }

    void keyBackClicked() {
        auto* fields = m_fields.self();
        if (fields->musicNode && fields->musicNode->isEditing()) {
            fields->musicNode->cancelEdit();
            return;
        }
        if (fields->sfxNode && fields->sfxNode->isEditing()) {
            fields->sfxNode->cancelEdit();
            return;
        }
        PauseLayer::keyBackClicked();
    }
};
