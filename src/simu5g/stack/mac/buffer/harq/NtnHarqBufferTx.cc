//
//                  Simu5G
//
// Authors: Giovanni Nardini, Giovanni Stea, Antonio Virdis (University of Pisa)
//
// This file is part of a software released under the license included in file
// "license.pdf". Please read LICENSE and README files before using it.
// The above files and the present reference are part of the software itself,
// and cannot be removed from it.
//

#include "simu5g/stack/mac/buffer/harq/NtnHarqBufferTx.h"

#include <cstdio>

#include "simu5g/common/binder/Binder.h"
#include "simu5g/stack/mac/LteMacBase.h"

namespace simu5g {

using namespace omnetpp;

std::vector<bool> NtnHarqFeedbackConfig::read(cComponent *mac, const char *enabledPar, const char *exceptionsPar, unsigned int numProcesses)
{
    bool enabled = mac->par(enabledPar);
    std::vector<bool> processes(numProcesses, enabled);

    cStringTokenizer tokenizer(mac->par(exceptionsPar), ", ");
    if (!enabled && tokenizer.hasMoreTokens())
        throw cRuntimeError(mac, "%s lists processes without feedback, but %s = false already disables it for all of them",
                exceptionsPar, enabledPar);

    while (tokenizer.hasMoreTokens()) {
        const char *token = tokenizer.nextToken();
        unsigned int first, last;
        int length = 0;
        if (sscanf(token, "%u-%u%n", &first, &last, &length) != 2 || token[length] != '\0') {
            length = 0;
            if (sscanf(token, "%u%n", &first, &length) != 1 || token[length] != '\0')
                throw cRuntimeError(mac, "%s: '%s' is neither a HARQ process nor a range such as 1-31", exceptionsPar, token);
            last = first;
        }
        if (first > last || last >= numProcesses)
            throw cRuntimeError(mac, "%s: '%s' is not within the %u HARQ processes configured", exceptionsPar, token, numProcesses);

        for (unsigned int i = first; i <= last; ++i)
            processes[i] = false;
    }
    return processes;
}

void NtnHarqFeedbackConfig::read(cComponent *mac, unsigned int numProcesses)
{
    downlink_ = read(mac, "harqFeedbackEnabledDl", "ntnDownlinkHarqFeedbackDisabled", numProcesses);
    uplink_ = read(mac, "harqFeedbackEnabledUl", "ntnUplinkHarqModeB", numProcesses);
}

NtnHarqBufferTx::NtnHarqBufferTx(Binder *binder, unsigned int numProc, LteMacBase *owner, LteMacBase *dstMac, Direction dir, simtime_t decodingTime)
    : LteHarqBufferTx(binder, numProc, owner, dstMac), dir_(dir), decodingTime_(decodingTime)
{
    bool agree = dstMac->harqProcesses() == numProc;
    for (unsigned int i = 0; agree && i < numProc; ++i)
        agree = owner->isHarqFeedbackEnabled(dir, i) == dstMac->isHarqFeedbackEnabled(dir, i);

    if (!agree)
        throw cRuntimeError("NtnHarqBufferTx: %s and %s have different %s HARQ processes. Set harqProcesses, "
                "harqFeedbackEnabledDl/Ul, ntnDownlinkHarqFeedbackDisabled and ntnUplinkHarqModeB to the same "
                "values at the gNodeB and at the UE.",
                owner->getFullPath().c_str(), dstMac->getFullPath().c_str(), dirToA(dir).c_str());
}

unsigned char NtnHarqBufferTx::findProcessWithFeedback() const
{
    // Occupied until acknowledged, so starting from zero spreads transmissions by itself. It also
    // gives Msg3 process 0, the one TS 38.321 clause 5.4.2.1 reserves for it, whenever it is free.
    for (unsigned int i = 0; i < numProc_; ++i) {
        if (processes_[i]->isEmpty() && macOwner_->isHarqFeedbackEnabled(dir_, i))
            return i;
    }
    return HARQ_NONE;
}

unsigned char NtnHarqBufferTx::findProcessWithoutFeedback() const
{
    // In turn, see LteHarqBufferTx::firstAvailable().
    for (unsigned int n = 0; n < numProc_; ++n) {
        unsigned int i = (nextAcid_ + n) % numProc_;
        if (!processes_[i]->isEmpty() || macOwner_->isHarqFeedbackEnabled(dir_, i))
            continue;

        simtime_t lastUsed = SIMTIME_ZERO;
        for (Codeword cw = 0; cw < MAX_CODEWORDS; ++cw)
            lastUsed = std::max(lastUsed, processes_[i]->getTxTime(cw));

        if (lastUsed == SIMTIME_ZERO || NOW - lastUsed >= decodingTime_)
            return i;
    }
    return HARQ_NONE;
}

unsigned char NtnHarqBufferTx::findProcess() const
{
    unsigned char acid = feedbackPreferred_ ? findProcessWithFeedback() : findProcessWithoutFeedback();
    if (acid == HARQ_NONE)
        acid = feedbackPreferred_ ? findProcessWithoutFeedback() : findProcessWithFeedback();
    return acid;
}

UnitList NtnHarqBufferTx::firstAvailable()
{
    if (selectedAcid_ != HARQ_NONE)
        return LteHarqBufferTx::firstAvailable();

    UnitList ret;
    ret.first = findProcess();
    if (ret.first != HARQ_NONE) {
        ret.second = processes_[ret.first]->emptyUnitsIds();
        if (!macOwner_->isHarqFeedbackEnabled(dir_, ret.first))
            nextAcid_ = (ret.first + 1) % numProc_;
    }
    return ret;
}

NtnHarqBufferTx *createNtnHarqBufferTx(Binder *binder, LteMacBase *owner, LteMacBase *dstMac, Direction dir, inet::GHz carrierFrequency)
{
    double slotDuration = binder->getSlotDurationFromNumerologyIndex(binder->getNumerologyIndexFromCarrierFreq(carrierFrequency));
    simtime_t decodingTime = dstMac->par("harqFbEvaluationTimer").intValue() * slotDuration;

    return new NtnHarqBufferTx(binder, owner->harqProcesses(), owner, dstMac, dir, decodingTime);
}

} //namespace
