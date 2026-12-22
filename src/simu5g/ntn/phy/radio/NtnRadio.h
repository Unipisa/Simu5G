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

#ifndef _NTNRADIO_H_
#define _NTNRADIO_H_

#include "simu5g/stack/phy/radio/CellularRadio.h"

namespace simu5g {

/**
 * See the NED documentation of NtnRadio.
 */
class NtnRadio : public CellularRadio
{
  protected:
    bool transparentRelay_ = false;

  protected:
    void initialize(int stage) override;
    void handleMessage(cMessage *msg) override;
    void transmit(AirFrame *frame) override;
};

} // namespace simu5g

#endif
