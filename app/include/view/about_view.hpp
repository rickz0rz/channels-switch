// The About screen: the name and version of the app, the project page, and the server in use.

#pragma once

#include <borealis.hpp>

namespace channels_switch {

class AboutActivity : public brls::Activity {
public:
    brls::View* createContentView() override;
};

}  // namespace channels_switch
