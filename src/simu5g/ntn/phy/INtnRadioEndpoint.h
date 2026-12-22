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

#ifndef _INTNRADIOENDPOINT_H_
#define _INTNRADIOENDPOINT_H_

namespace simu5g {

class IAntennaModel;

/**
 * What the NTN channel model needs to know about a radio of a satellite path, besides what
 * IRadioEndpoint tells. The PHYs of these radios implement both interfaces.
 */
class INtnRadioEndpoint
{
  public:
    virtual ~INtnRadioEndpoint() = default;

    /** The antenna the radio uses on the satellite link. */
    virtual const IAntennaModel *getNtnAntennaModel() const = 0;

    /**
     * Whether the radio is on the feeder link, between gateway and satellite, rather than on the
     * service link, between satellite and UE. A satellite has one radio on each, with the same node id.
     */
    virtual bool isFeederLinkRadio() const = 0;
};

} // namespace simu5g

#endif
