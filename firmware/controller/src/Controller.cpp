#include "meshdeck/Controller.h"
#include <cmath>

namespace meshdeck {
bool validProfile(const Profile& p) {
    bool terminated = false;
    for (char c : p.name) if (c == '\0') { terminated = true; break; }
    const bool protocolOk = p.protocol == Protocol::MeshCore ||
                            p.protocol == Protocol::Meshtastic;
    // Basic representational checks only. The radio adapter must enforce
    // board capabilities and regional transmission limits separately.
    return p.id != 0 && p.name[0] != '\0' && terminated && protocolOk &&
           p.frequencyHz >= 150000000u && p.frequencyHz <= 960000000u &&
           p.bandwidthHz > 0 && p.bandwidthHz <= 500000u &&
           p.spreadingFactor >= 5 && p.spreadingFactor <= 12 &&
           p.codingRateDenominator >= 5 && p.codingRateDenominator <= 8 &&
           p.txDbm >= -9 && p.txDbm <= 22;
}

Controller::Controller(RadioAdapter& radio, ProfileStore& store, const Profile& initial)
    : radio_(radio), store_(store), active_(initial) {
    radioFault_ = !validProfile(initial);
}

SwitchState Controller::request(const Profile& target, bool pending) {
    if (radioFault_ || state_ == SwitchState::AwaitingDecision ||
        state_ == SwitchState::WaitingForAck) return SwitchState::Busy;
    if (!validProfile(target)) return state_ = SwitchState::Invalid;
    if (target.id == active_.id) return state_ = SwitchState::Active;
    target_ = target;
    if (pending) return state_ = SwitchState::AwaitingDecision;
    return activate();
}

SwitchState Controller::wait() {
    if (state_ != SwitchState::AwaitingDecision) return SwitchState::Busy;
    return state_ = SwitchState::WaitingForAck;
}
SwitchState Controller::cancel() {
    if (state_ != SwitchState::AwaitingDecision &&
        state_ != SwitchState::WaitingForAck) return SwitchState::Busy;
    target_ = {};
    return state_ = SwitchState::Idle;
}
SwitchState Controller::switchNow() {
    if (state_ != SwitchState::AwaitingDecision &&
        state_ != SwitchState::WaitingForAck) return SwitchState::Busy;
    // The caller must cancel retry jobs and mark the message unconfirmed
    // before invoking this method.
    return activate();
}
SwitchState Controller::acknowledgmentFinished(bool delivered) {
    if (state_ != SwitchState::WaitingForAck) return SwitchState::Busy;
    if (!delivered) {
        target_ = {};
        return state_ = SwitchState::Idle;
    }
    return activate();
}
SwitchState Controller::activate() {
    if (!radio_.stop()) {
        radioFault_ = true;
        return state_ = SwitchState::RestoreFailed;
    }
    if (!radio_.start(target_)) {
        // A failed start may leave the radio partially configured.
        if (!radio_.stop() || !radio_.start(active_)) {
            radioFault_ = true;
            return state_ = SwitchState::RestoreFailed;
        }
        return state_ = SwitchState::StartFailed;
    }
    active_ = target_;
    // The radio is already on the new profile if persistence fails.
    if (!store_.saveActive(active_.id)) return state_ = SwitchState::SaveFailed;
    return state_ = SwitchState::Active;
}

static Quality classify(float value, float good, float marginal) {
    if (!std::isfinite(value) || !std::isfinite(good) ||
        !std::isfinite(marginal) || good < marginal) return Quality::Stale;
    return value >= good ? Quality::Good :
           value >= marginal ? Quality::Marginal : Quality::Bad;
}
SignalQuality evaluateSignal(const SignalSample& s, uint32_t now,
                             uint32_t profile, const SignalLimits& l) {
    if (!s.valid || s.profileId != profile || l.staleAfterMs == 0 ||
        static_cast<uint32_t>(now - s.timestampMs) >= l.staleAfterMs)
        return {Quality::Stale, Quality::Stale};
    return {classify(s.rssiDbm, l.rssiGood, l.rssiMarginal),
            classify(s.snrDb, l.snrGood, l.snrMarginal)};
}
const char* qualityLabel(Quality q) {
    switch (q) {
    case Quality::Good: return "Good";
    case Quality::Marginal: return "Marginal";
    case Quality::Bad: return "Bad";
    default: return "No recent signal";
    }
}
} // namespace meshdeck
