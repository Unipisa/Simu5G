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

#ifndef _NTNHARQBUFFERTX_H_
#define _NTNHARQBUFFERTX_H_

#include <vector>

#include "simu5g/stack/mac/buffer/harq/LteHarqBufferTx.h"
#include "simu5g/stack/mac/buffer/harq/LteHarqProcessTx.h"

namespace simu5g {

/**
 * A process that, without feedback, is free as soon as its PDU has been sent.
 */
class NtnHarqProcessTx : public LteHarqProcessTx
{
  protected:
    bool feedbackEnabled_;

  public:
    NtnHarqProcessTx(Binder *binder, unsigned char acid, unsigned int numProcesses, LteMacBase *owner, LteMacBase *dstMac, bool feedbackEnabled);
    inet::Packet *extractPdu(Codeword cw) override;
};

/**
 * Transmission buffer whose processes may have H-ARQ feedback or not, each on its own.
 *
 * The MAC tells whether the next PDU should have feedback. The PDU gets a free process of
 * that kind or, if there is none, of the other kind.
 */
class NtnHarqBufferTx : public LteHarqBufferTx
{
  protected:
    opp_component_ptr<Binder> binder_;
    std::vector<bool> feedbackEnabled_; // by process
    bool feedbackPreferred_ = true;

    // The processes without feedback are used in turn, starting from this one
    unsigned int nextAcid_ = 0;

    // How long the receiver takes to decode a PDU, in slots and as a time
    int decodingSlots_;
    simtime_t decodingTime_;

  protected:
    /** A process with or without feedback that can take a new PDU, HARQ_NONE if there is none. */
    virtual unsigned char findFreeProcess(bool withFeedback) const;

  public:
    /** The size of feedbackEnabled is the number of processes. */
    NtnHarqBufferTx(Binder *binder, LteMacBase *owner, LteMacBase *dstMac, const std::vector<bool>& feedbackEnabled);

    void setFeedbackPreferred(bool preferred) { feedbackPreferred_ = preferred; }

    /** Changes nothing, so it can also be used just to know whether there is a free process. */
    UnitList firstAvailable() override;

    void insertPdu(unsigned char acid, Codeword cw, inet::Packet *pkt) override;

    /**
     * Takes a NACK for the PDUs whose feedback should have arrived by now. The PDU or its feedback was
     * sent with the satellite too low: the process would wait for ever. The delay is that of the path.
     */
    virtual void nackMissingFeedback(simtime_t roundTripDelay);
};

/**
 * The slots after which a process without feedback can carry another PDU: those that the
 * receiver takes to decode the previous one, plus one, as the propagation delay may be shorter
 * for the second PDU than for the first.
 */
int getHarqDecodingSlots(LteMacBase *receiver);

/** Calls nackMissingFeedback() for all the buffers of a MAC. */
void nackMissingHarqFeedback(std::map<GHz, HarqTxBuffers>& buffers, simtime_t roundTripDelay);

} // namespace simu5g

#endif
