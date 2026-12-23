//
//                  Simu5G
//
// Copyright (C) 2012-2021 Giovanni Nardini, Giovanni Stea, Antonio Virdis et al. (University of Pisa)
// Copyright (C) 2022-2026 Giovanni Nardini, Giovanni Stea et al. (University of Pisa)
//
// This file is part of a software released under the license included in file
// "license.pdf". Please read LICENSE and README files before using it.
// The above files and the present reference are part of the software itself,
// and cannot be removed from it.
//

#include "simu5g/ntn/common/NtnTimers.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include <inet/common/ModuleAccess.h>

#include "simu5g/common/binder/Binder.h"
#include "simu5g/ntn/binder/NtnBinder.h"
#include "simu5g/ntn/stack/mac/NtnNrMacGnb.h"
#include "simu5g/stack/mac/LteMacBase.h"

namespace simu5g {

using namespace omnetpp;

namespace {

struct AllowedValues {
    const char *name;
    std::vector<int> ms; // in ascending order
};

void appendRange(std::vector<int>& values, int first, int last, int step)
{
    for (int value = first; value <= last; value += step)
        values.push_back(value);
}

AllowedValues makePollRetransmit()
{
    std::vector<int> ms = { 1, 2, 3, 4 };
    appendRange(ms, 5, 250, 5);
    ms.insert(ms.end(), { 300, 350, 400, 450, 500, 800, 1000, 2000, 4000 });
    return { "t-PollRetransmit", ms };
}

AllowedValues makeReassembly()
{
    std::vector<int> ms;
    appendRange(ms, 0, 100, 5);
    appendRange(ms, 110, 200, 10);
    ms.insert(ms.end(), { 210, 220, 340, 350, 550, 1100, 1650, 2200 });
    return { "t-Reassembly", ms };
}

AllowedValues makeStatusProhibit()
{
    std::vector<int> ms = { 0, 1, 2, 3, 4 };
    appendRange(ms, 5, 250, 5);
    ms.insert(ms.end(), { 300, 350, 400, 450, 500, 800, 1000, 1200, 1600, 2000, 2400 });
    return { "t-StatusProhibit", ms };
}

const AllowedValues& getAllowedValues(NtnTimer timer)
{
    static const AllowedValues pollRetransmit = makePollRetransmit();
    static const AllowedValues reassembly = makeReassembly();
    static const AllowedValues statusProhibit = makeStatusProhibit();
    static const AllowedValues retxBsr = { "retxBSR-Timer", { 10, 20, 40, 80, 160, 320, 640, 1280, 2560, 5120, 10240 } };
    static const AllowedValues racBackoff = { "random access backoff", { 5, 10, 20, 30, 40, 60, 80, 120, 160, 240, 320, 480, 960, 1920 } };

    switch (timer) {
        case NtnTimer::POLL_RETRANSMIT: return pollRetransmit;
        case NtnTimer::REASSEMBLY: return reassembly;
        case NtnTimer::STATUS_PROHIBIT: return statusProhibit;
        case NtnTimer::RETX_BSR: return retxBsr;
        case NtnTimer::RAC_BACKOFF: return racBackoff;
    }
    throw cRuntimeError("getAllowedValues: unknown timer %d", (int)timer);
}

} // namespace

simtime_t roundUpToAllowedValue(NtnTimer timer, simtime_t value)
{
    const AllowedValues& allowed = getAllowedValues(timer);
    for (int ms : allowed.ms)
        if (SimTime(ms, SIMTIME_MS) >= value)
            return SimTime(ms, SIMTIME_MS);
    throw cRuntimeError("The round-trip delay of the cell asks for a %s of %g ms, and the largest that the standard allows is %d ms",
            allowed.name, value.dbl() * 1000, allowed.ms.back());
}

simtime_t roundDownToAllowedValue(NtnTimer timer, simtime_t value)
{
    const AllowedValues& allowed = getAllowedValues(timer);
    int result = allowed.ms.front();
    for (int ms : allowed.ms)
        if (SimTime(ms, SIMTIME_MS) <= value)
            result = ms;
    return SimTime(result, SIMTIME_MS);
}

int64_t durationToSlots(simtime_t duration, double slotDuration)
{
    // the tolerance is for a duration that is a whole number of slots
    return (int64_t)std::ceil(duration.dbl() / slotDuration - 1e-6);
}

simtime_t getCellRoundTripDelayOfBearer(cComponent *rlcEntity)
{
    auto *module = check_and_cast<cModule *>(rlcEntity);
    auto *mac = inet::getModuleFromPar<LteMacBase>(module->par("macModule"), module);
    auto *ntnBinder = inet::getModuleFromPar<NtnBinder>(module->par("ntnBinderModule"), module);
    return ntnBinder->getCellRoundTripDelay(mac->getMacCellId());
}

simtime_t computeNtnReassemblyTimer(cComponent *rlcEntity, simtime_t roundTripDelay)
{
    simtime_t configured = rlcEntity->par("ntnReassemblyTimer");
    if (configured >= SIMTIME_ZERO)
        return configured;

    auto *module = check_and_cast<cModule *>(rlcEntity);
    auto *mac = inet::getModuleFromPar<LteMacBase>(module->par("macModule"), module);

    // The gNB receives uplink data, the UE downlink data
    Direction direction = mac->getNodeType() == NODEB ? UL : DL;
    auto *binder = inet::getModuleFromPar<Binder>(mac->par("binderModule"), mac);
    auto *gnbMac = check_and_cast<NtnNrMacGnb *>(binder->getMacByNodeId(mac->getMacCellId()));
    const std::vector<bool>& feedback = gnbMac->getHarqFeedback(direction);
    if (std::find(feedback.begin(), feedback.end(), true) == feedback.end())
        return rlcEntity->par("t_Reassembly");    // H-ARQ sends everything once

    int transmissions = mac->par("maxHarqRtx").intValue() + 1;
    return roundUpToAllowedValue(NtnTimer::REASSEMBLY, roundTripDelay * transmissions);
}

} // namespace simu5g
