#include "modules/ui/screenRegistry.h"
#include "modules/ui/screens/HomeScreen.h"
#include "modules/ui/screens/SettingsScreen.h"
#include "modules/ui/screens/SetpointScreen.h"
#include "modules/ui/screens/ItemSelectorScreen.h"
#include "modules/ui/screens/PreferencesScreen.h"
#include "modules/ui/screens/ThresholdsScreen.h"

static HomeScreen homeScreen;
static SettingsScreen settingsScreen;
static SetpointScreen setpointScreen;
static ItemSelectorScreen itemSelectorScreen;
static PreferencesScreen preferencesScreen;
static ThresholdsScreen thresholdsScreen;

const std::array<Screen*, static_cast<size_t>(ScreenId::Count)> screenTable = {
    &homeScreen,
    &settingsScreen,
    &setpointScreen,
    &itemSelectorScreen,
    &preferencesScreen,
    &thresholdsScreen
};

const std::array<ScreenId, 1> screens_that_need_global_topbar = {
    ScreenId::Settings,
    // ScreenId::Sensors,
    // ScreenId::AirQuality,
    // ScreenId::Settings, current Settings changes to Menu
};
