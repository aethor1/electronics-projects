#include "GameApi.h"

namespace games {

Host host;

extern const App kChessApp, kDotsApp, kFourApp, kTicTacApp, kPongApp, kFlapApp, kSnakeApp, kMergeApp;

const App kApps[] = {kChessApp, kDotsApp, kFourApp, kTicTacApp, kPongApp, kFlapApp, kSnakeApp, kMergeApp};
const size_t kAppCount = sizeof(kApps) / sizeof(kApps[0]);

}
