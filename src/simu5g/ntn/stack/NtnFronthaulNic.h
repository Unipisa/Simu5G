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

#ifndef _NTNFRONTHAULNIC_H_
#define _NTNFRONTHAULNIC_H_

#include <omnetpp.h>

namespace simu5g {

using namespace omnetpp;

/**
 * See the NED documentation of NtnFronthaulNic.
 */
class NtnFronthaulNic : public cSimpleModule
{
  protected:
    void handleMessage(cMessage *msg) override;
};

} // namespace simu5g

#endif
