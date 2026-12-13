#include "GameApi.h"

namespace games {

Host host;

}

extern const games::App kFlapApp, kSnakeApp, kMergeApp;

namespace games {

const App kApps[] = {kFlapApp, kSnakeApp, kMergeApp};
const size_t kAppCount = sizeof(kApps) / sizeof(kApps[0]);

}
