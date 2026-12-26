#include "ui/autobuild_catalog_activity.hpp"

#include "net/http_client.hpp"
#include "ui/autobuild_card.hpp"
#include "ui/autobuild_detail_activity.hpp"
#include "ui/zonai_wisp_overlay.hpp"
#include "util/image_loader.hpp"
#include "util/totk_log.hpp"

#include <borealis/core/application.hpp>
#include <borealis/core/box.hpp>
#include <borealis/core/touch/tap_gesture.hpp>
#include <borealis/views/applet_frame.hpp>
#include <borealis/views/image.hpp>
#include <borealis/views/label.hpp>
#include <borealis/views/scrolling_frame.hpp>

#include <algorithm>
#include <functional>

namespace totk::ui {

namespace {
constexpr int kGridColumns = 3;
}  // namespace

AutobuildCatalogActivity::AutobuildCatalogActivity() = default;

brls::View* AutobuildCatalogActivity::createContentView() {
    auto* root = new brls::Box();
    root->setAxis(brls::Axis::COLUMN);
    root->setWidthPercentage(100);
    root->setHeightPercentage(100);
    root->setPadding(16, 16, 16, 16);
    root_ = root;

    // Outside the list, so something can be focused while it is loading or empty.
    numberRow_ = new brls::Box();
    numberRow_->setAxis(brls::Axis::ROW);
    numberRow_->setAlignItems(brls::AlignItems::CENTER);
    numberRow_->setWidthPercentage(100);
    numberRow_->setHeight(48);
    numberRow_->setShrink(0);
    numberRow_->setMarginBottom(10);
    numberRow_->setPadding(0, 16, 0, 16);
    numberRow_->setCornerRadius(6);
    numberRow_->setBackgroundColor(nvgRGBA(255, 255, 255, 12));
    numberRow_->setFocusable(true);

    auto* numberTitle = new brls::Label();
    numberTitle->setFocusable(false);
    numberTitle->setFontSize(17);
    numberTitle->setGrow(1.0f);
    numberTitle->setText("Open a build by its number");
    numberRow_->addView(numberTitle);

    auto* numberHint = new brls::Label();
    numberHint->setFocusable(false);
    numberHint->setFontSize(14);
    numberHint->setTextColor(nvgRGB(160, 160, 160));
    numberHint->setText("Find builds at hyruleworks.com on your phone or PC");
    numberRow_->addView(numberHint);

    numberRow_->registerAction("Open", brls::BUTTON_A, [this](brls::View*) {
        brls::sync([this]() { openByNumber(); });
        return true;
    });
    numberRow_->addGestureRecognizer(new brls::TapGestureRecognizer(numberRow_));
    root->addView(numberRow_);

    statusLabel_ = new brls::Label();
    statusLabel_->setFocusable(false);
    statusLabel_->setFontSize(15);
    statusLabel_->setTextColor(nvgRGB(160, 160, 160));
    statusLabel_->setMarginBottom(8);
    root->addView(statusLabel_);

    listFrame_ = new brls::ScrollingFrame();
    listFrame_->setGrow(1.0f);
    listFrame_->setWidthPercentage(100);
    listFrame_->setScrollingBehavior(brls::ScrollingBehavior::CENTERED);
    listFrame_->setFocusable(false);

    listBox_ = new brls::Box();
    listBox_->setAxis(brls::Axis::COLUMN);
    listBox_->setWidthPercentage(100);
    listFrame_->setContentView(listBox_);
    root->addView(listFrame_);

    root->registerAction(
        "Back", brls::BUTTON_B,
        [](brls::View*) {
            brls::Application::popActivity(brls::TransitionAnimation::FADE);
            return true;
        },
        false, true);
    root->registerAction("Open by Number", brls::BUTTON_X, [this](brls::View*) {
        openByNumber();
        return true;
    });
    root->registerAction("Refresh", brls::BUTTON_Y, [this](brls::View*) {
        brls::sync([this]() { refresh(); });
        return true;
    });
    root->registerAction("Newer", brls::BUTTON_LB, [this](brls::View*) {
        brls::sync([this]() {
            if (!loading_ && page_ > 0) loadPage(page_ - 1);
        });
        return true;
    });
    root->registerAction("Older", brls::BUTTON_RB, [this](brls::View*) {
        brls::sync([this]() {
            if (!loading_ && !pages_.empty() && (page_ + 1 < pages_.size() || nextBelow_ > 1)) loadPage(page_ + 1);
        });
        return true;
    });

    auto* frame = new brls::AppletFrame(root);
    totk::ui::setCenteredHeaderTitle(frame, "HyruleWorks Catalog");
    totk::ui::attachEditorBackground(frame);

    refresh();
    return frame;
}

void AutobuildCatalogActivity::refresh() {
    pages_.clear();
    nextBelow_ = 0;
    loadPage(0);
}

void AutobuildCatalogActivity::loadPage(size_t page) {
    ++loadGeneration_;
    const int generation = loadGeneration_;

    if (page < pages_.size()) {
        page_ = page;
        builds_ = pages_[page];
        renderBuilds();
        return;
    }

    loading_ = true;
    if (statusLabel_) statusLabel_->setText(page == 0 ? "Loading the newest builds..." : "Loading older builds...");
    brls::Application::giveFocus(numberRow_);  // off the cards about to go
    if (listBox_) listBox_->clearViews(false);
    rowImages_.clear();

    const int below = nextBelow_;
    brls::async([this, generation, page, below]() {
        std::vector<totk::net::HyruleWorksBuildSummary> builds;
        std::string error;
        int nextBelow = below;
        const bool ok = page == 0 ? totk::net::fetchHyruleWorksLatestBuilds(builds, error)
                                  : totk::net::fetchHyruleWorksOlderBuilds(nextBelow, builds, error);
        brls::sync([this, generation, page, nextBelow, ok, builds, error]() {
            if (generation != loadGeneration_) return;  // a newer request has started
            loading_ = false;
            if (!ok) {
                if (page > 0) {
                    brls::Application::notify(error);
                    loadPage(page - 1);  // already fetched
                } else if (statusLabel_) {
                    statusLabel_->setText(error.empty() ? "Failed to load catalog." : error);
                }
                return;
            }

            if (page == 0) {
                nextBelow_ = builds.front().id;
                for (const auto& build : builds) nextBelow_ = std::min(nextBelow_, build.id);
            } else {
                nextBelow_ = nextBelow;
            }

            // Builds without a blueprint can't be imported.
            std::vector<totk::net::HyruleWorksBuildSummary> importable;
            for (const auto& build : builds) {
                if (!build.caiFileUrl.empty()) importable.push_back(build);
            }
            pages_.push_back(std::move(importable));
            loadPage(page);
        });
    });
}

void AutobuildCatalogActivity::renderBuilds() {
    if (!listBox_) return;
    listBox_->clearViews(false);
    rowImages_.clear();

    if (statusLabel_) {
        const bool more = page_ + 1 < pages_.size() || nextBelow_ > 1;
        std::string status = "Page " + std::to_string(page_ + 1);
        if (builds_.empty()) status += " has no builds with a blueprint to import";
        status += more ? ".  L / R: newer / older builds" : ".  L: newer builds. This is the last page";
        statusLabel_->setText(status);
    }

    std::vector<AutobuildCardSpec> cards;
    cards.reserve(builds_.size());
    for (const auto& build : builds_) {
        AutobuildCardSpec spec;
        spec.title = build.name.empty() ? "(untitled)" : build.name;
        spec.statusText = "by " + (build.creator.empty() ? std::string("unknown") : build.creator);
        spec.statusColor = nvgRGB(160, 160, 160);

        const int buildId = build.id;
        spec.onSelect = [buildId]() { pushAutobuildDetailActivity(buildId); };
        cards.push_back(std::move(spec));
    }
    buildAutobuildCardGrid(listBox_, kGridColumns, cards, &rowImages_);

    brls::View* firstFocusable = nullptr;
    for (brls::View* row : listBox_->getChildren()) {
        auto* rowBox = dynamic_cast<brls::Box*>(row);
        if (!rowBox) continue;
        for (brls::View* card : rowBox->getChildren()) {
            if (card && card->isFocusable()) {
                firstFocusable = card;
                break;
            }
        }
        if (firstFocusable) break;
    }
    brls::Application::giveFocus(firstFocusable ? firstFocusable : numberRow_);

    loadThumbnails(loadGeneration_);
}

void AutobuildCatalogActivity::loadThumbnails(int generation) {
    std::vector<std::string> urls;
    urls.reserve(builds_.size());
    for (const auto& build : builds_) {
        urls.push_back(build.imageUrl.empty() ? std::string() : totk::net::hyruleWorksImageCdnUrl(build.imageUrl, 200));
    }

    brls::async([this, generation, urls]() {
        const std::vector<totk::net::HttpResponse> responses = totk::net::HttpClient::getMany(urls);
        brls::sync([this, generation, responses]() {
            if (generation != loadGeneration_) return;

            std::vector<brls::Image*> thumbs;
            std::vector<std::function<bool(brls::Image*)>> loaders;
            for (size_t i = 0; i < responses.size() && i < rowImages_.size(); ++i) {
                thumbs.push_back(rowImages_[i]);
                if (!responses[i].success) {
                    loaders.emplace_back();
                    continue;
                }
                const auto& body = responses[i].body;
                loaders.push_back([body](brls::Image* thumb) { return totk::loadJpegFromMem(thumb, body); });
            }
            totk::ui::applyAutobuildIconsStaggered(thumbs, loaders,
                                                   [this, generation]() { return generation == loadGeneration_; });
        });
    });
}

void AutobuildCatalogActivity::openByNumber() {
    brls::Application::getImeManager()->openForNumber(
        [](long number) {
            if (number > 0 && number < 100000000) pushAutobuildDetailActivity(static_cast<int>(number));
        },
        "Build number", "The number at the end of hyruleworks.com/builds/...", 8);
}

void pushAutobuildCatalogActivity() {
    brls::Application::pushActivity(new AutobuildCatalogActivity(), brls::TransitionAnimation::FADE);
}

}  // namespace totk::ui
