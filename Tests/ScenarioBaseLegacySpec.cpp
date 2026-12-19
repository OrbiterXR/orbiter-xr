// Copyright (c) OrbiterXR contributors
// Licensed under the MIT License

#define ORBITER_MODULE
#include "orbitersdk.h"
#include <cmath>
#include <string>

namespace {
class LegacySpec : public oapi::Module {
public:
  explicit LegacySpec(HINSTANCE module) : oapi::Module(module) {}

  void clbkSimulationStart(RenderMode) override
  {
    char vesselName[] = "GL-01";
    OBJHANDLE handle = oapiGetVesselByName(vesselName);
    VESSEL *vessel = handle ? oapiGetVesselInterface(handle) : nullptr;
    bool ok = vessel != nullptr;
    char moonName[] = "Moon";
    OBJHANDLE moon = oapiGetGbodyByName(moonName);
    VESSELSTATUS current{};
    if (vessel) vessel->GetStatus(current);
    if (moon && current.rbody == moon) {
      char baseName[] = "Brighton Beach";
      OBJHANDLE base = oapiGetBaseByName(moon, baseName);
      ok = base && current.base == base && current.status == 1 && current.port == -1;
      char message[] = "ScenarioBaseForcedPadSpec PASS";
      char failure[] = "ScenarioBaseForcedPadSpec FAIL";
      oapiWriteLog(ok ? message : failure);
      return;
    }
    if (vessel) {
      auto run = [vessel](const char *const *lines, size_t count, double lng, double lat) {
        VESSELSTATUS status{};
        status.vdata[0].x = 1;
        status.vdata[0].y = 2;
        status.port = 3;
        for (size_t i = 0; i < count; ++i) {
          std::string line(lines[i]);
          vessel->ParseScenarioLine(&line[0], &status);
        }
        const double rad = 3.14159265358979323846 / 180;
        return status.status == 1 && !status.base && status.port == -1 &&
          std::fabs(status.vdata[0].x - lng * rad) < 1e-10 &&
          std::fabs(status.vdata[0].y - lat * rad) < 1e-10;
      };
      const char *missing[] = {"STATUS Landed Earth", "BASE NoSuchBase:4"};
      const char *partial[] = {"STATUS Landed Earth", "BASE NoSuchBase:4", "POS 12"};
      const char *before[] = {"STATUS Landed Earth", "POS -80 28", "BASE NoSuchBase:4"};
      const char *after[] = {"STATUS Landed Earth", "BASE NoSuchBase:4", "POS -80 28"};
      const char *zero[] = {"STATUS Landed Earth", "POS 0 0", "BASE NoSuchBase:4"};
      const char *last[] = {"STATUS Landed Earth", "BASE NoSuchBase:4", "POS -80 28", "POS 12"};
      ok = run(missing, 2, 0, 0) && run(partial, 3, 0, 0) &&
        run(before, 3, -80, 28) && run(after, 3, -80, 28) &&
        run(zero, 3, 0, 0) && run(last, 4, -80, 28);
    }
    char message[] = "ScenarioBaseLegacySpec PASS";
    char failure[] = "ScenarioBaseLegacySpec FAIL";
    oapiWriteLog(ok ? message : failure);
  }
};
LegacySpec *spec = nullptr;
}

DLLCLBK void InitModule(HINSTANCE module)
{
  spec = new LegacySpec(module);
  oapiRegisterModule(spec);
}

DLLCLBK void ExitModule(HINSTANCE)
{
  delete spec;
}
