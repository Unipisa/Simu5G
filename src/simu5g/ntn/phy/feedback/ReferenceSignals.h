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

#ifndef _REFERENCESIGNALS_H_
#define _REFERENCESIGNALS_H_

#include <vector>

#include <inet/common/packet/Packet.h>

#include "simu5g/common/LteCommon.h"

namespace simu5g {

using namespace omnetpp;

class Binder;
class IRadioEndpoint;

// What a base station and a UE need to measure the channel on reference signals (CSI-RS and SRS) sent
// over the air. Nothing here depends on how the signals reach the receiver.

/**
 * Tells a PHY when to send its periodic reference signal.
 */
class ReferenceSignalTimer
{
  protected:
    cSimpleModule *owner_ = nullptr;
    cMessage *timer_ = nullptr;
    simtime_t period_;

  public:
    ~ReferenceSignalTimer();

    void initialize(cSimpleModule *owner, const char *name);

    /** Sends at once, and then once per period; a period of zero switches the signal off. */
    void start(simtime_t period);
    void stop();

    /** If the message is this timer, schedules the next signal and returns true: one has to be sent now. */
    bool handleMessage(cMessage *msg);
};

/**
 * The CQI measured on a reference signal.
 */
class ReferenceSignalMeasurement
{
  public:
    /**
     * A packet that reports to the MAC of the base station the CQI of a UE, computed for the given
     * target BLER from the SINR per band that was measured on one carrier.
     */
    static inet::Packet *createCqiReport(Binder *binder, double targetBler, MacNodeId ueId, Direction dir, const std::vector<double>& sinr);

    /** Records the measured SINR, in the statistics of the UE in both directions. */
    static void emitMeasuredSinr(IRadioEndpoint *ue, Direction dir, GHz carrierFrequency, const std::vector<double>& sinr);
};

} // namespace simu5g

#endif
