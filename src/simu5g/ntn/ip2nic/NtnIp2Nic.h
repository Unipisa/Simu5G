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

#ifndef _NTNIP2NIC_H_
#define _NTNIP2NIC_H_

#include "simu5g/ntn/binder/NtnBinder.h"
#include "simu5g/stack/ip2nic/Ip2Nic.h"

namespace simu5g {

/**
 * See the NED documentation of NtnIp2Nic.
 */
class NtnIp2Nic : public Ip2Nic
{
  protected:
    inet::ModuleRefByPar<NtnBinder> ntnBinder_;
    cMessage *startTimer_ = nullptr;

  protected:
    void initialize(int stage) override;
    void handleMessage(cMessage *msg) override;

    /** Whether the gateway and the satellite of the cell are both in the network. */
    virtual bool isSatellitePathPresent() const;
    virtual void registerAssociation();
    virtual void reportSatellitePath();

  public:
    ~NtnIp2Nic() override { cancelAndDelete(startTimer_); }
};

} // namespace simu5g

#endif
