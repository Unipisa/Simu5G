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

#ifndef _NTNSCHEDULERGNBUL_H_
#define _NTNSCHEDULERGNBUL_H_

#include <vector>

#include "simu5g/stack/mac/amc/UserTxParams.h"
#include "simu5g/stack/mac/scheduler/NrSchedulerGnbUl.h"

namespace simu5g {

/**
 * See the NED documentation of NtnSchedulerGnbUl.
 */
class NtnSchedulerGnbUl : public NrSchedulerGnbUl
{
  protected:
    // The transmission parameters that were replaced by those of Msg3 in this slot
    struct ReplacedTxParams {
        MacNodeId nodeId;
        GHz carrierFrequency;
        UserTxParams txParams;
    };
    std::vector<ReplacedTxParams> replacedTxParams_;

  public:
    bool checkEligibility(MacNodeId id, Codeword& cw, GHz carrierFrequency) override;
    bool racschedule(GHz carrierFrequency, BandLimitVector *bandLim = nullptr) override;

    /** Gives the AMC back the parameters that racschedule() replaced, when the grants of the slot have been sent. */
    virtual void restoreTxParams();
};

} // namespace simu5g

#endif
