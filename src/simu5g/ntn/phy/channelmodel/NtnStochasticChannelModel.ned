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

package simu5g.ntn.phy.channelmodel;

import simu5g.stack.phy.channelmodel.StochasticChannelModel;

//
// The channel model of one of the two links of a transparent satellite path,
// the service link or the feeder link, for all the radios on it. It is a
// submodule of ~NtnRadioMedium.
//
// The formulas are those of 3GPP TR 38.811: line-of-sight probability, path
// loss with clutter, shadowing, building penetration, atmospheric absorption,
// scintillation and frequency-selective fading, by scenario and elevation of
// the satellite. The scenario is that of the gNodeB of the cell (its scenario
// parameter), one of NTN_OPEN, NTN_RURAL, NTN_SUBURBAN, NTN_URBAN and
// NTN_DENSE_URBAN. In NTN_OPEN there are no obstacles: the link is always in
// line of sight, without shadowing, fading and building penetration.
// Gains, losses and noise figure are those of the antenna models of the two
// radios, and so is the transmit power of gateways and satellites. A UE
// transmits with the ueTxPower of its PHY. All powers are per resource block.
//
// Line of sight, shadowing and fading belong to a pair of nodes, and are drawn
// again when its ground end has moved, whatever the satellite does.
//
// The satellite evaluates the first hop of a frame and writes its SINR in the
// frame; the receiver of the second hop combines the two. The evaluations that
// involve no frame cover both hops.
//
// Interference between satellite links is not modeled: enabling it is an
// error. The parameters of ~StochasticChannelModel about the terrestrial
// formulas (such as pathLossType, thermalNoise and fadingType) are not used.
//
simple NtnStochasticChannelModel extends StochasticChannelModel
{
    parameters:
        string ntnBinderModule = default("ntnBinder");
        bool feederLink; // Whether this is the model of the feeder link rather than of the service link
        double frequencyOffset @unit(Hz) = default(0Hz); // How far the frequency of the link is from that of the carrier

        fixedLos = default(true);
        correlationDistance = default(50m); // How far the ground end moves before the LOS state and the shadowing are drawn again
        bgCellInterference = default(false);
        extCellInterference = default(false);
        d2dInterference = default(false);

        @class(NtnStochasticChannelModel);
}
