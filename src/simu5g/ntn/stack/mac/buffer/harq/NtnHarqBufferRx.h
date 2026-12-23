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

#ifndef _NTNHARQBUFFERRX_H_
#define _NTNHARQBUFFERRX_H_

#include <vector>

#include "simu5g/stack/mac/buffer/harq/LteHarqBufferRx.h"
#include "simu5g/stack/mac/buffer/harq/LteHarqProcessRx.h"

namespace simu5g {

/**
 * A process that, without feedback, does not wait for retransmissions either: a PDU received
 * with errors is discarded.
 */
class NtnHarqProcessRx : public LteHarqProcessRx
{
  public:
    NtnHarqProcessRx(unsigned char acid, LteMacBase *owner, Binder *binder, bool feedbackEnabled);
};

/**
 * The receiving side of NtnHarqBufferTx.
 */
class NtnHarqBufferRx : public LteHarqBufferRx
{
  protected:
    std::vector<bool> feedbackEnabled_; // by process

  protected:
    void sendFeedback() override;

  public:
    /** The size of feedbackEnabled is the number of processes. */
    NtnHarqBufferRx(LteMacBase *owner, Binder *binder, MacNodeId srcId, const std::vector<bool>& feedbackEnabled);
};

} // namespace simu5g

#endif
