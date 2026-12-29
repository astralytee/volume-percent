#ifdef NUMERIC_VOLUME_SELFTEST

#include "VolumePercentNode.hpp"
#include "VolumeValueLogic.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/AppDelegate.hpp>
#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/GameLevelManager.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/MenuLayer.hpp>
#include <Geode/binding/PauseLayer.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/Slider.hpp>
#include <Geode/binding/SliderThumb.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/utils/Keyboard.hpp>

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace {

std::filesystem::path scratchDir() {
    if (char const* custom = std::getenv("NUMERIC_VOLUME_REPORT_DIR"); custom && *custom) {
        return std::filesystem::path(custom);
    }
    return std::filesystem::path((Mod::get()->getSaveDir() / "selftest").native());
}

struct TestLog {
    std::vector<std::string> failures;
    std::vector<std::string> passed;

    void check(bool cond, std::string const& name, std::string const& detail = "") {
        if (cond) {
            passed.push_back(name);
            log::info("[SelfTest PASS] {}", name);
        } else {
            std::string msg = detail.empty() ? name : fmt::format("{} ({})", name, detail);
            failures.push_back(msg);
            log::error("[SelfTest FAIL] {}", msg);
        }
    }

    void writeReport(std::filesystem::path const& path) const {
        std::filesystem::create_directories(path.parent_path());
        std::ofstream out(path);
        out << "{\n";
        out << "  \"passedCount\": " << passed.size() << ",\n";
        out << "  \"failedCount\": " << failures.size() << ",\n";
        out << "  \"failures\": [\n";
        for (size_t i = 0; i < failures.size(); ++i) {
            out << "    \"" << failures[i] << "\"" << (i + 1 < failures.size() ? "," : "") << "\n";
        }
        out << "  ]\n";
        out << "}\n";
    }
};

void captureNodePng(CCNode* target, std::filesystem::path const& outFile) {
    auto winSize = CCDirector::get()->getWinSize();
    int w = std::max(1, static_cast<int>(std::lround(winSize.width)));
    int h = std::max(1, static_cast<int>(std::lround(winSize.height)));
    auto* rt = CCRenderTexture::create(w, h, kCCTexture2DPixelFormat_RGBA8888, GL_DEPTH24_STENCIL8);
    if (!rt) {
        log::error("[SelfTest] Failed to create CCRenderTexture {}x{}", w, h);
        return;
    }
    rt->setPosition(winSize * 0.5f);
    rt->beginWithClear(0.0f, 0.0f, 0.0f, 1.0f);
    target->visit();
    rt->end();

    if (auto* img = rt->newCCImage(true)) {
        std::filesystem::create_directories(outFile.parent_path());
        img->saveToFile(outFile.string().c_str(), false);
        delete img;
    }
}

void sendKey(enumKeyCodes key, KeyboardInputData::Action action) {
    KeyboardInputData data(key, action, {}, 0.0, KeyboardModifier::None);
    KeyboardInputEvent(key).send(data);
}

CCRect worldBox(CCNode* node) {
    auto size = node->getContentSize();
    auto bl = node->convertToWorldSpace({0.0f, 0.0f});
    auto tr = node->convertToWorldSpace({size.width, size.height});
    return {
        std::min(bl.x, tr.x),
        std::min(bl.y, tr.y),
        std::abs(tr.x - bl.x),
        std::abs(tr.y - bl.y),
    };
}

nvc::VolumePercentNode* findPercentNode(PauseLayer* pause, std::string_view idSuffix) {
    auto fullId = Mod::get()->expandSpriteName(idSuffix);
    return typeinfo_cast<nvc::VolumePercentNode*>(pause->getChildByIDRecursive(fullId));
}

void runPhase1Tests() {
    TestLog log;
    auto outDir = scratchDir();

    // 1. Create a real PlayLayer and PauseLayer on Stereo Madness (level 1).
    auto* level = GameLevelManager::sharedState()->getMainLevel(1, false);
    if (!level) {
        level = GJGameLevel::create();
    }
    auto* playScene = PlayLayer::scene(level, false);
    CCDirector::get()->replaceScene(playScene);

    auto* playLayer = PlayLayer::get();
    log.check(playLayer != nullptr, "PlayLayer created");
    if (!playLayer) {
        log.writeReport(outDir / "selftest_phase1.json");
        std::exit(1);
    }

    // Set baseline volumes (75% Music, 100% SFX) for clean default screenshot
    auto* fmod = FMODAudioEngine::get();
    fmod->setBackgroundMusicVolume(0.75f);
    fmod->setEffectsVolume(1.0f);
    if (fmod->m_unkChannel) {
        fmod->m_unkChannel->setVolume(1.0f);
    }

    playLayer->pauseGame(false);
    auto* pause = playScene->getChildByType<PauseLayer>(0);
    log.check(pause != nullptr, "PauseLayer opened via PlayLayer::pauseGame");
    if (!pause) {
        log.writeReport(outDir / "selftest_phase1.json");
        std::exit(1);
    }

    auto* musicNode = findPercentNode(pause, "music-volume-percent");
    auto* sfxNode = findPercentNode(pause, "sfx-volume-percent");
    log.check(musicNode != nullptr && sfxNode != nullptr, "Both VolumePercentNodes attached");

    if (musicNode && sfxNode) {
        log.check(
            std::string(musicNode->getLabel()->getString()) == "Music: 75%",
            "Initial music label matches vanilla terminology (Music: 75%)",
            musicNode->getLabel()->getString()
        );
        log.check(
            std::string(sfxNode->getLabel()->getString()) == "SFX: 100%",
            "Initial SFX label matches vanilla terminology (SFX: 100%)",
            sfxNode->getLabel()->getString()
        );

        // Capture default PauseLayer screenshot
        captureNodePng(playScene, outDir / "pause_default.png");

        // Capture Music editing screenshot
        musicNode->enterEditMode();
        log.check(musicNode->isEditing(), "Music entered edit mode");
        log.check(musicNode->getInput()->isVisible(), "TextInput visible while editing");
        log.check(!musicNode->getLabelButton()->isEnabled(), "Label button disabled while editing");
        captureNodePng(playScene, outDir / "pause_editing_music.png");

        // Test Escape cancels editing and restores 75% without closing PauseLayer
        CCIMEDispatcher::sharedDispatcher()->dispatchInsertText("20", 2, KEY_None);
        sendKey(KEY_Escape, KeyboardInputData::Action::Press);
        sendKey(KEY_Escape, KeyboardInputData::Action::Release);
        log.check(!musicNode->isEditing(), "Escape exits edit mode");
        log.check(nvc::percentFromVolume(fmod->m_musicVolume) == 75, "Escape preserves previous volume (75%)");
        log.check(std::string(musicNode->getLabel()->getString()) == "Music: 75%", "Escape restores label");
        log.check(pause->getParent() != nullptr, "Escape during edit does not close PauseLayer");

        // Test 0% and 100%
        musicNode->enterEditMode();
        CCIMEDispatcher::sharedDispatcher()->dispatchInsertText("0", 1, KEY_Zero);
        sendKey(KEY_Enter, KeyboardInputData::Action::Press);
        sendKey(KEY_Enter, KeyboardInputData::Action::Release);
        log.check(nvc::percentFromVolume(fmod->m_musicVolume) == 0, "Music set to 0%");
        log.check(nvc::percentFromVolume(pause->m_musicSlider->getValue()) == 0, "Music slider synced to 0%");
        log.check(std::string(musicNode->getLabel()->getString()) == "Music: 0%", "Music label shows 0%");

        sfxNode->enterEditMode();
        CCIMEDispatcher::sharedDispatcher()->dispatchInsertText("0", 1, KEY_Zero);
        sendKey(KEY_Enter, KeyboardInputData::Action::Press);
        sendKey(KEY_Enter, KeyboardInputData::Action::Release);
        log.check(nvc::percentFromVolume(fmod->m_sfxVolume) == 0, "SFX set to 0%");

        musicNode->enterEditMode();
        CCIMEDispatcher::sharedDispatcher()->dispatchInsertText("100", 3, KEY_None);
        sendKey(KEY_Enter, KeyboardInputData::Action::Press);
        sendKey(KEY_Enter, KeyboardInputData::Action::Release);
        log.check(nvc::percentFromVolume(fmod->m_musicVolume) == 100, "Music set to 100%");
        log.check(nvc::percentFromVolume(pause->m_musicSlider->getValue()) == 100, "Music slider synced to 100%");

        // Test 1-digit, 2-digit, 3-digit, and sub-deadzone 1% & 2%
        for (int val : {1, 2, 5, 42, 100}) {
            sfxNode->enterEditMode();
            auto s = std::to_string(val);
            CCIMEDispatcher::sharedDispatcher()->dispatchInsertText(s.c_str(), static_cast<int>(s.size()), KEY_None);
            sendKey(KEY_Enter, KeyboardInputData::Action::Press);
            sendKey(KEY_Enter, KeyboardInputData::Action::Release);
            log.check(
                nvc::percentFromVolume(fmod->m_sfxVolume) == val &&
                nvc::percentFromVolume(pause->m_sfxSlider->getValue()) == val &&
                std::string(sfxNode->getLabel()->getString()) == fmt::format("SFX: {}%", val),
                fmt::format("SFX manual input {}% syncs audio, slider, and label", val)
            );
        }

        // Test letters & special characters rejected by input filter
        musicNode->enterEditMode();
        musicNode->getInput()->setString("", false);
        CCIMEDispatcher::sharedDispatcher()->dispatchInsertText("abc!@#$%.", 9, KEY_None);
        log.check(musicNode->getInput()->getString().empty(), "Letters and special chars rejected by filter");
        CCIMEDispatcher::sharedDispatcher()->dispatchInsertText("-", 1, KEY_OEMMinus);
        sendKey(KEY_Enter, KeyboardInputData::Action::Press);
        sendKey(KEY_Enter, KeyboardInputData::Action::Release);
        log.check(nvc::percentFromVolume(fmod->m_musicVolume) == 100, "Bare '-' rejected without changing volume");

        // Test out-of-range clamping (>100 and <0)
        musicNode->enterEditMode();
        CCIMEDispatcher::sharedDispatcher()->dispatchInsertText("250", 3, KEY_None);
        sendKey(KEY_Enter, KeyboardInputData::Action::Press);
        sendKey(KEY_Enter, KeyboardInputData::Action::Release);
        log.check(nvc::percentFromVolume(fmod->m_musicVolume) == 100, "250 clamped to 100%");

        musicNode->enterEditMode();
        CCIMEDispatcher::sharedDispatcher()->dispatchInsertText("-25", 3, KEY_None);
        sendKey(KEY_Enter, KeyboardInputData::Action::Press);
        sendKey(KEY_Enter, KeyboardInputData::Action::Release);
        log.check(nvc::percentFromVolume(fmod->m_musicVolume) == 0, "-25 clamped to 0%");

        // Test switching between manual input and slider dragging (including mid-edit drag)
        musicNode->enterEditMode();
        CCIMEDispatcher::sharedDispatcher()->dispatchInsertText("88", 2, KEY_None);
        pause->m_musicSlider->setValue(0.35f);
        pause->musicSliderChanged(pause->m_musicSlider->getThumb());
        log.check(!musicNode->isEditing(), "Dragging slider cancels active edit mode");
        log.check(
            std::string(musicNode->getLabel()->getString()) == "Music: 35%",
            "Slider drag immediately updates percentage to Music: 35%",
            musicNode->getLabel()->getString()
        );

        // Test slider drag below 0.03f mute threshold
        pause->m_sfxSlider->setValue(0.01f);
        pause->sfxSliderChanged(pause->m_sfxSlider->getThumb());
        log.check(
            std::string(sfxNode->getLabel()->getString()) == "SFX: 0%",
            "Slider drag below 0.03f syncs label to true muted 0%",
            sfxNode->getLabel()->getString()
        );
    }

    // Test opening & closing PauseLayer multiple times (5 cycles)
    for (int cycle = 0; cycle < 5; ++cycle) {
        auto* p = PauseLayer::create(false);
        playScene->addChild(p, 50);
        auto* mn = findPercentNode(p, "music-volume-percent");
        auto* sn = findPercentNode(p, "sfx-volume-percent");
        log.check(mn != nullptr && sn != nullptr, fmt::format("PauseLayer reopen cycle {} attaches nodes", cycle + 1));
        if (mn) {
            mn->enterEditMode();
            log.check(mn->isEditing(), fmt::format("PauseLayer cycle {} edit mode works", cycle + 1));
        }
        p->removeFromParentAndCleanup(true);
    }

    // Test multiple screen resolutions / aspect ratios
    auto* egl = CCEGLView::get();
    auto origWinSize = CCDirector::get()->getWinSize();
    struct ResCase { char const* name; float w; float h; };
    ResCase cases[] = {
        {"16:9", 569.0f, 320.0f},
        {"16:10", 512.0f, 320.0f},
        {"4:3", 427.0f, 320.0f},
        {"21:9", 747.0f, 320.0f},
    };
    for (auto const& rc : cases) {
        egl->setDesignResolutionSize(rc.w, rc.h, kResolutionExactFit);
        auto* p = PauseLayer::create(false);
        playScene->addChild(p, 50);
        auto* mn = findPercentNode(p, "music-volume-percent");
        auto* sn = findPercentNode(p, "sfx-volume-percent");
        if (mn && sn && p->m_musicSlider && p->m_sfxSlider) {
            auto mb = worldBox(mn);
            auto sb = worldBox(sn);
            auto mSliderCenter = p->m_musicSlider->convertToWorldSpace({0.0f, 0.0f});
            auto sSliderCenter = p->m_sfxSlider->convertToWorldSpace({0.0f, 0.0f});
            bool centered = std::abs(mb.getMidX() - mSliderCenter.x) < 0.5f &&
                            std::abs(sb.getMidX() - sSliderCenter.x) < 0.5f;
            bool above = mb.getMinY() > mSliderCenter.y + 12.0f && sb.getMinY() > sSliderCenter.y + 12.0f;
            log.check(centered && above, fmt::format("Resolution {} centering & clearance", rc.name));
        } else {
            log.check(false, fmt::format("Resolution {} missing nodes", rc.name));
        }
        p->removeFromParentAndCleanup(true);
    }
    egl->setDesignResolutionSize(origWinSize.width, origWinSize.height, kResolutionExactFit);

    // Set distinctive values for Phase 2 persistence test (37% Music, 64% SFX)
    if (musicNode && sfxNode) {
        musicNode->enterEditMode();
        CCIMEDispatcher::sharedDispatcher()->dispatchInsertText("37", 2, KEY_None);
        sendKey(KEY_Enter, KeyboardInputData::Action::Press);
        sendKey(KEY_Enter, KeyboardInputData::Action::Release);

        sfxNode->enterEditMode();
        CCIMEDispatcher::sharedDispatcher()->dispatchInsertText("64", 2, KEY_None);
        sendKey(KEY_Enter, KeyboardInputData::Action::Press);
        sendKey(KEY_Enter, KeyboardInputData::Action::Release);
    }

    AppDelegate::get()->trySaveGame(true);
    log.writeReport(outDir / "selftest_phase1.json");
    CCDirector::get()->end();
}

void runPhase2Tests() {
    TestLog log;
    auto outDir = scratchDir();

    auto* fmod = FMODAudioEngine::get();
    int musicPct = nvc::percentFromVolume(fmod->m_musicVolume);
    int sfxPct = nvc::percentFromVolume(fmod->m_sfxVolume);
    log.check(musicPct == 37, "Persisted Music volume loaded after restart (37%)", std::to_string(musicPct));
    log.check(sfxPct == 64, "Persisted SFX volume loaded after restart (64%)", std::to_string(sfxPct));

    auto* pause = PauseLayer::create(false);
    CCDirector::get()->getRunningScene()->addChild(pause, 50);
    auto* musicNode = findPercentNode(pause, "music-volume-percent");
    auto* sfxNode = findPercentNode(pause, "sfx-volume-percent");
    if (musicNode && sfxNode) {
        log.check(
            std::string(musicNode->getLabel()->getString()) == "Music: 37%",
            "Restarted PauseLayer displays Music: 37%",
            musicNode->getLabel()->getString()
        );
        log.check(
            std::string(sfxNode->getLabel()->getString()) == "SFX: 64%",
            "Restarted PauseLayer displays SFX: 64%",
            sfxNode->getLabel()->getString()
        );
    } else {
        log.check(false, "Phase 2 PauseLayer missing percent nodes");
    }
    pause->removeFromParentAndCleanup(true);

    log.writeReport(outDir / "selftest_phase2.json");
    CCDirector::get()->end();
}

} // namespace

class $modify(SelfTestMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) {
            return false;
        }

        static bool s_started = false;
        if (s_started) {
            return true;
        }

        char const* mode = std::getenv("NUMERIC_VOLUME_RUN_TESTS");
        if (!mode || !*mode) {
            return true;
        }

        s_started = true;
        std::string modeStr = mode;
        queueInMainThread([modeStr]() {
            if (modeStr == "phase1") {
                runPhase1Tests();
            } else if (modeStr == "phase2") {
                runPhase2Tests();
            }
        });
        return true;
    }
};

#endif
