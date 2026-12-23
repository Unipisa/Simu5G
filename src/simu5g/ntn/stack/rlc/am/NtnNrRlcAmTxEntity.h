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

#ifndef _NTNNRRLCAMTXENTITY_H_
#define _NTNNRRLCAMTXENTITY_H_

#include "simu5g/stack/rlc/am/NrRlcAmTxEntity.h"

namespace simu5g {

/**
 * See the NED documentation of NtnNrRlcAmTxEntity.
 */
class NtnNrRlcAmTxEntity : public NrRlcAmTxEntity
{
  protected:
    void initialize(int stage) override;

  public:
    /** The poll retransmission timer in a satellite cell with the given round-trip delay. */
    virtual simtime_t computePollRetransmitTimer(simtime_t roundTripDelay) const;
};

} // namespace simu5g

#endif
