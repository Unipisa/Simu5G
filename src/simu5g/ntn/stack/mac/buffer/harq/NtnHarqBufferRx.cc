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

#include "simu5g/ntn/stack/mac/buffer/harq/NtnHarqBufferRx.h"

#include "simu5g/common/binder/Binder.h"

namespace simu5g {

NtnHarqProcessRx::NtnHarqProcessRx(unsigned char acid, LteMacBase *owner, Binder *binder, bool feedbackEnabled)
    : LteHarqProcessRx(acid, owner, binder)
{
    if (!feedbackEnabled)
        maxHarqRtx_ = 0;
}

NtnHarqBufferRx::NtnHarqBufferRx(LteMacBase *owner, Binder *binder, MacNodeId srcId, const std::vector<bool>& feedbackEnabled)
    : LteHarqBufferRx(binder, owner, feedbackEnabled.size(), srcId), feedbackEnabled_(feedbackEnabled)
{
    initMacUe();
    for (unsigned int i = 0; i < numHarqProcesses_; i++)
        processes_[i] = new NtnHarqProcessRx(i, owner, binder, feedbackEnabled_[i]);

    dir = (owner->getNodeType() == NODEB) ? UL : DL;
}

void NtnHarqBufferRx::sendFeedback()
{
    // The outcome of a decoded PDU is recorded in the process by createFeedback(), so that is needed also if nothing is sent
    for (unsigned int i = 0; i < numHarqProcesses_; i++)
        for (Codeword cw = 0; cw < MAX_CODEWORDS; cw++)
            if (!feedbackEnabled_[i] && processes_[i]->isEvaluated(cw))
                delete processes_[i]->createFeedback(cw);

    LteHarqBufferRx::sendFeedback();
}

} // namespace simu5g
