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

#ifndef _NTNHARQBUFFERTX_H_
#define _NTNHARQBUFFERTX_H_

#include <vector>

#include "simu5g/stack/mac/buffer/harq/LteHarqBufferTx.h"

namespace simu5g {

//
// Per-process HARQ feedback configuration of an NTN MAC: TS 38.331
// downlinkHARQ-FeedbackDisabled and uplinkHARQ-Mode (mode A = feedback, mode B = none).
// Fixed for the whole run, like the RRC configuration it stands for.
//
class NtnHarqFeedbackConfig
{
  protected:
    std::vector<bool> downlink_;
    std::vector<bool> uplink_;

    static std::vector<bool> read(omnetpp::cComponent *mac, const char *enabledPar, const char *exceptionsPar, unsigned int numProcesses);

  public:
    // Reads the parameters both NTN MAC types declare.
    void read(omnetpp::cComponent *mac, unsigned int numProcesses);

    bool isFeedbackEnabled(Direction dir, unsigned char acid) const { return (dir == UL ? uplink_ : downlink_).at(acid); }
};

//
// Transmit HARQ buffer whose processes may or may not wait for feedback, one by one.
//
// The transmitter says before each new PDU whether it should be protected by
// retransmissions, and gets a process of that kind if one is free, otherwise one of the
// other kind: sending it is better than dropping it.
//
class NtnHarqBufferTx : public LteHarqBufferTx
{
  protected:
    Direction dir_;
    bool feedbackPreferred_ = true;

    // How long the receiver keeps a process busy to decode a PDU. A process without feedback is
    // free at the transmitter as soon as it is used, but cannot carry another PDU before this.
    omnetpp::simtime_t decodingTime_;

    // The process firstAvailable() would return for a new PDU, or HARQ_NONE.
    unsigned char findProcess() const;
    unsigned char findProcessWithFeedback() const;
    unsigned char findProcessWithoutFeedback() const;

  public:
    // Aborts if the two ends do not agree on which processes have feedback.
    NtnHarqBufferTx(Binder *binder, unsigned int numProc, LteMacBase *owner, LteMacBase *dstMac, Direction dir, omnetpp::simtime_t decodingTime);

    void setFeedbackPreferred(bool preferred) { feedbackPreferred_ = preferred; }

    // False if a new PDU would be dropped.
    bool hasFreeProcess() const { return findProcess() != HARQ_NONE; }

    UnitList firstAvailable() override;
};

// Creates the buffer for new transmissions from owner to dstMac on the given carrier.
NtnHarqBufferTx *createNtnHarqBufferTx(Binder *binder, LteMacBase *owner, LteMacBase *dstMac, Direction dir, inet::GHz carrierFrequency);

} //namespace

#endif
