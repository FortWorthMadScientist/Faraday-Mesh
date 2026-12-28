#include "meshdeck/Controller.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace meshdeck;

static Profile profile(uint32_t id, Protocol protocol) {
    Profile p{};
    p.id = id;
    p.name[0] = 'P';
    p.protocol = protocol;
    p.frequencyHz = 910525000;
    p.bandwidthHz = 62500;
    p.spreadingFactor = 7;
    p.codingRateDenominator = 5;
    p.txDbm = 10;
    return p;
}
struct FakeRadio : RadioAdapter {
    int stops = 0, starts = 0;
    uint32_t failId = 0, running = 1;
    bool failStop = false;
    bool stop() override {
        ++stops;
        if (failStop) return false;
        running = 0;
        return true;
    }
    bool start(const Profile& p) override {
        ++starts;
        if (p.id == failId) return false;
        running = p.id;
        return true;
    }
};
struct FakeStore : ProfileStore {
    bool fail = false;
    uint32_t saved = 1;
    bool saveActive(uint32_t id) override {
        if (fail) return false;
        saved = id;
        return true;
    }
};
int main() {
    const Profile core = profile(1, Protocol::MeshCore);
    const Profile tastic = profile(2, Protocol::Meshtastic);
    assert(validProfile(core) && validProfile(tastic));
    Profile invalid = core; invalid.name.fill('X');
    assert(!validProfile(invalid));
    invalid = core; invalid.spreadingFactor = 13;
    assert(!validProfile(invalid));
    FakeRadio radio;
    FakeStore store;
    Controller c(radio, store, core);
    assert(c.request(tastic, true) == SwitchState::AwaitingDecision);
    assert(radio.stops == 0 && c.active().id == 1);
    assert(c.cancel() == SwitchState::Idle);
    assert(c.request(tastic, true) == SwitchState::AwaitingDecision);
    assert(c.wait() == SwitchState::WaitingForAck);
    assert(c.request(tastic, false) == SwitchState::Busy);
    assert(c.acknowledgmentFinished(false) == SwitchState::Idle);
    assert(radio.stops == 0);
    assert(c.request(tastic, true) == SwitchState::AwaitingDecision);
    c.wait();
    assert(c.acknowledgmentFinished(true) == SwitchState::Active);
    assert(c.active().id == 2 && radio.running == 2 && store.saved == 2);
    assert(c.request(core, true) == SwitchState::AwaitingDecision);
    assert(c.switchNow() == SwitchState::Active);
    assert(c.active().id == 1 && radio.running == 1 && store.saved == 1);
    radio.failId = 2;
    assert(c.request(tastic, false) == SwitchState::StartFailed);
    assert(c.active().id == 1 && radio.running == 1 && !c.radioFault());
    radio.failId = 0; store.fail = true;
    assert(c.request(tastic, false) == SwitchState::SaveFailed);
    assert(c.active().id == 2 && radio.running == 2 && store.saved == 1);
    radio.failStop = true;
    assert(c.request(core, false) == SwitchState::RestoreFailed);
    assert(c.radioFault() && c.request(core, false) == SwitchState::Busy);
    const SignalLimits limits{-100, -115, 3, -5, 1000};
    SignalSample sample{-92, -10, 100, 1, true};
    auto q = evaluateSignal(sample, 200, 1, limits);
    assert(q.rssi == Quality::Good && q.snr == Quality::Bad);
    sample = {-108, 0, 100, 1, true};
    q = evaluateSignal(sample, 200, 1, limits);
    assert(q.rssi == Quality::Marginal && q.snr == Quality::Marginal);
    q = evaluateSignal(sample, 1100, 1, limits);
    assert(q.rssi == Quality::Stale && q.snr == Quality::Stale);
    q = evaluateSignal(sample, 200, 2, limits);
    assert(q.rssi == Quality::Stale);
    sample = {-92, NAN, UINT32_MAX - 49, 1, true};
    q = evaluateSignal(sample, 50, 1, limits);
    assert(q.rssi == Quality::Good && q.snr == Quality::Stale);
    std::puts("MeshDeck controller tests passed");
}
