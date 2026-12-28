#include <Arduino.h>
#include "meshdeck/Controller.h"

// Serial-only bench harness. This adapter never accesses the SX1262.
// No real mesh traffic is transmitted or received.
using namespace meshdeck;
class SimulatedRadio : public RadioAdapter {
public:
    bool stop() override { return true; }
    bool start(const Profile&) override { return true; }
};
class VolatileStore : public ProfileStore {
public:
    uint32_t last = 1;
    bool saveActive(uint32_t id) override { last = id; return true; }
};
static Profile makeProfile(uint32_t id, const char* name, Protocol protocol) {
    Profile p{};
    p.id = id;
    snprintf(p.name.data(), p.name.size(), "%s", name);
    p.protocol = protocol;
    p.frequencyHz = 910525000;
    p.bandwidthHz = 62500;
    p.spreadingFactor = 7;
    p.codingRateDenominator = 5;
    p.txDbm = 10;
    return p;
}
static Profile core = makeProfile(1, "Bench MeshCore", Protocol::MeshCore);
static Profile tastic = makeProfile(2, "Bench Meshtastic", Protocol::Meshtastic);
static SimulatedRadio radio;
static VolatileStore store;
static Controller controller(radio, store, core);
static bool pending = false;
static void show() {
    Serial.printf("Active: %s | state: %u | pending: %s\n",
                  controller.active().name.data(), (unsigned)controller.state(),
                  pending ? "yes" : "no");
}
void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("Faraday Mesh Rev A - SIMULATED RADIO, serial bench only");
    Serial.println("m=MeshCore t=Meshtastic p=pending w=wait a=ack x=timeout n=switch now c=cancel");
    show();
}
void loop() {
    if (!Serial.available()) { delay(10); return; }
    const char key = (char)Serial.read();
    switch (key) {
    case 'm': controller.request(core, pending); break;
    case 't': controller.request(tastic, pending); break;
    case 'p': pending = true; break;
    case 'w': controller.wait(); break;
    case 'a': pending = false; controller.acknowledgmentFinished(true); break;
    case 'x': pending = false; controller.acknowledgmentFinished(false); break;
    case 'n': pending = false; controller.switchNow(); break;
    case 'c': controller.cancel(); break;
    default: return;
    }
    show();
}
