// pacificrim - ReXGlue Recompiled Project

#include "generated/default/pacificrim_init.h"

#ifdef PR_NATIVE
#include "pacificrim_app_native.h"
#else
#include "pacificrim_app.h"
#endif

REX_DEFINE_APP(pacificrim, PacificrimApp::Create)
