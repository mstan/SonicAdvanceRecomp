#include "multiplayer_launch.h"
#include "../src/sa1_extended_view.h"

gbarecomp::GbaNetplayLaunch gba_view_probe_game() {
    gbarecomp::GbaNetplayLaunch game;
    game.program_id="sonic-advance-eur-native-probe";
    game.view_policy={true,true,sa1::install_extended_view,nullptr,sa1::reset_extended_view};
    return game;
}
