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

package simu5g.ntn.phy.medium;

import simu5g.stack.phy.channelmodel.IChannelModel;
import simu5g.stack.phy.medium.CellularRadioMedium;

//
// The radio medium of a network with satellite links. Besides the channel
// models of ~CellularRadioMedium, which evaluate the terrestrial links, it has
// two for each carrier that evaluate the two hops of a transparent satellite
// path: the service link, between satellite and UE, and the feeder link,
// between gateway and satellite.
//
// The model is chosen by the link, not by the frequency. Both use the
// configured carrier, with its resource blocks and its numerology, and frames
// name that carrier on the feeder link too. The satellite translates the
// frequency: the feeder model computes the propagation at the frequency of the
// carrier plus feederFrequencyOffset.
//
module NtnRadioMedium extends CellularRadioMedium
{
    parameters:
        string ntnBinderModule = default("ntnBinder");
        string ntnChannelModelType = default("NtnStochasticChannelModel"); // The channel model of the satellite links, one per carrier and link
        double feederFrequencyOffset @unit(Hz) = default(25GHz); // How far the feeder link is above the service link in frequency
        @class(NtnRadioMedium);
    submodules:
        ntnServiceChannelModel[numCarriers]: <ntnChannelModelType> like IChannelModel {
            componentCarrierModule = "carrierAggregation.componentCarrier[" + string(index) + "]";
            feederLink = false;
            @display("p=320,60,col;g=ntnService");
        }
        ntnFeederChannelModel[numCarriers]: <ntnChannelModelType> like IChannelModel {
            componentCarrierModule = "carrierAggregation.componentCarrier[" + string(index) + "]";
            feederLink = true;
            frequencyOffset = parent.feederFrequencyOffset;
            shadowing = default(false); // a gateway is placed where nothing obstructs its satellite
            @display("p=440,60,col;g=ntnFeeder");
        }
}
