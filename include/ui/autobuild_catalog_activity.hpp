#pragma once

#include <string>
#include <vector>

#include <borealis.hpp>

#include "net/hyruleworks_client.hpp"

namespace totk::ui {

// HyruleWorks browser: the newest builds first, and any build by its number.
class AutobuildCatalogActivity : public brls::Activity {
public:
    AutobuildCatalogActivity();

    brls::View* createContentView() override;

private:
    void refresh();              // forget every page and start again
    void loadPage(size_t page);  // 0 = newest
    void renderBuilds();
    void loadThumbnails(int generation);
    void openByNumber();

    // Pages already fetched, so going back doesn't ask the site again.
    std::vector<std::vector<totk::net::HyruleWorksBuildSummary>> pages_;
    size_t page_ = 0;
    int nextBelow_ = 0;  // the next page starts below this build number
    bool loading_ = false;

    std::vector<totk::net::HyruleWorksBuildSummary> builds_;  // the page on screen
    int loadGeneration_ = 0;

    brls::Box* root_ = nullptr;
    brls::Box* numberRow_ = nullptr;
    brls::Label* statusLabel_ = nullptr;
    brls::ScrollingFrame* listFrame_ = nullptr;
    brls::Box* listBox_ = nullptr;
    std::vector<brls::Image*> rowImages_;
};

void pushAutobuildCatalogActivity();

}  // namespace totk::ui
