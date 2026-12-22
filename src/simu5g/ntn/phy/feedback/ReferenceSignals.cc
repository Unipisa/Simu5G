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

#include "simu5g/ntn/phy/feedback/ReferenceSignals.h"

#include <cmath>
#include <numeric>

#include "simu5g/common/binder/Binder.h"
#include "simu5g/stack/phy/channelmodel/IRadioEndpoint.h"
#include "simu5g/stack/phy/feedback/LteFeedbackComputationRealistic.h"
#include "simu5g/stack/phy/packet/LteFeedbackPkt.h"
#include "simu5g/stack/phy/radio/CellularReceiver.h"

namespace simu5g {

using namespace omnetpp;

ReferenceSignalTimer::~ReferenceSignalTimer()
{
    if (timer_ != nullptr)
        owner_->cancelAndDelete(timer_);
}

void ReferenceSignalTimer::initialize(cSimpleModule *owner, const char *name)
{
    owner_ = owner;
    timer_ = new cMessage(name);
}

void ReferenceSignalTimer::start(simtime_t period)
{
    if (period < SIMTIME_ZERO)
        throw cRuntimeError(owner_, "The period of %s cannot be negative", timer_->getName());
    stop();
    period_ = period;
    if (period_ > SIMTIME_ZERO)
        owner_->scheduleAt(simTime(), timer_);
}

void ReferenceSignalTimer::stop()
{
    owner_->cancelEvent(timer_);
}

bool ReferenceSignalTimer::handleMessage(cMessage *msg)
{
    if (msg != timer_)
        return false;
    owner_->scheduleAfter(period_, timer_);
    return true;
}

inet::Packet *ReferenceSignalMeasurement::createCqiReport(Binder *binder, double targetBler, MacNodeId ueId, Direction dir, const std::vector<double>& sinr)
{
    LteFeedbackComputationRealistic computation(binder, targetBler, sinr.size());
    LteFeedbackDoubleVector cqi = computation.computeFeedback(ALLBANDS, TYPE2_LOCALIZED, SINGLE_ANTENNA_PORT0, {{MACRO, 1}}, 0, 0, sinr, ueId);

    auto header = inet::makeShared<LteFeedbackPkt>();
    header->setSourceNodeId(ueId);
    if (dir == DL)
        header->setLteFeedbackDoubleVectorDl(cqi);
    else
        header->setLteFeedbackDoubleVectorUl(cqi);
    return new inet::Packet("feedback_pkt", header);
}

void ReferenceSignalMeasurement::emitMeasuredSinr(IRadioEndpoint *ue, Direction dir, GHz carrierFrequency, const std::vector<double>& sinr)
{
    double mean = std::accumulate(sinr.begin(), sinr.end(), 0.0) / sinr.size();
    if (std::isfinite(mean))
        ue->getReceiver()->emitMeasuredSinr(dir, carrierFrequency, mean);
}

} // namespace simu5g
