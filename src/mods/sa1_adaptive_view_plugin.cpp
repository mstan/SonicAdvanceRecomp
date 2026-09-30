#include "mod_runtime.h"
#include "sa1_extended_view.h"

GBA_MOD_CONSTRUCTOR(sa1_register_adaptive_view_plugin) {
    (void)gba_mod_register_reset_callback(sa1::reset_extended_view);
}
