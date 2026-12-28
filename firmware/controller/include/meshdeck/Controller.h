#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace meshdeck {

enum class Protocol : uint8_t { MeshCore, Meshtastic };

// Credentials and protocol identities belong in the protocol adapter's
// protected store, indexed by id. Never serialize this structure as raw bytes.
struct Profile {
    uint32_t id;
    std::array<char, 32> name;
    Protocol protocol;
    uint32_t frequencyHz;
    uint32_t bandwidthHz;
    uint8_t spreadingFactor;
    uint8_t codingRateDenominator;
    int8_t txDbm;
};

bool validProfile(const Profile& profile);

// Hardware and persistence are deliberately injected for bench testing.
// stop() must finish or safely abort any active radio transmission.
class RadioAdapter {
public:
    virtual ~RadioAdapter() = default;
    virtual bool stop() = 0;
    virtual bool start(const Profile& profile) = 0;
};

class ProfileStore {
public:
    virtual ~ProfileStore() = default;
    virtual bool saveActive(uint32_t profileId) = 0;
};

enum class SwitchState : uint8_t {
    Idle, AwaitingDecision, WaitingForAck, Active, Invalid, Busy,
    StartFailed, RestoreFailed, SaveFailed
};

class Controller {
public:
    // The caller supplies an already running, valid initial profile.
    Controller(RadioAdapter& radio, ProfileStore& store, const Profile& initial);
    SwitchState request(const Profile& target, bool messagePending);
    SwitchState wait();
    SwitchState cancel();
    SwitchState switchNow();
    // Timeout keeps the current profile active. A successful acknowledgment
    // completes the requested switch.
    SwitchState acknowledgmentFinished(bool delivered);
    const Profile& active() const { return active_; }
    SwitchState state() const { return state_; }
    bool radioFault() const { return radioFault_; }

private:
    SwitchState activate();
    RadioAdapter& radio_;
    ProfileStore& store_;
    Profile active_;
    Profile target_{};
    SwitchState state_ = SwitchState::Idle;
    bool radioFault_ = false;
};

enum class Quality : uint8_t { Good, Marginal, Bad, Stale };

struct SignalLimits {
    float rssiGood;
    float rssiMarginal;
    float snrGood;
    float snrMarginal;
    uint32_t staleAfterMs;
};

struct SignalSample {
    float rssiDbm;
    float snrDb;
    uint32_t timestampMs;
    uint32_t profileId;
    bool valid;
};

struct SignalQuality { Quality rssi; Quality snr; };
SignalQuality evaluateSignal(const SignalSample& sample, uint32_t nowMs,
                             uint32_t activeProfileId, const SignalLimits& limits);
const char* qualityLabel(Quality quality);
} // namespace meshdeck
