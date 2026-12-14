#pragma once
#include "Kit.h"
#include <string>
#include <vector>

namespace school {

struct WorkTerm {
    std::string number;
    std::string unit;
    bool cancel = false;
};

struct WorkFactor {
    WorkTerm top;
    WorkTerm bottom;
};

struct WorkSpec {
    WorkTerm given;
    std::vector<WorkFactor> factors;
    WorkTerm answer;
};

lv_obj_t *workView(lv_obj_t *parent, int x, int y, int width, const WorkSpec &spec);

}
