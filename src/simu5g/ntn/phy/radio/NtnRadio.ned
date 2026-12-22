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

package simu5g.ntn.phy.radio;

import simu5g.stack.phy.radio.CellularRadio;

//
// The radio of the nodes that relay the frames of a transparent satellite path:
// the NTN gateway and the satellite.
//
// The transmissions of these nodes are not kept by the radio medium. The medium
// keeps the transmissions that interfere with others, by carrier and on the slot
// grid of the carrier. A relayed frame leaves at any instant of a slot, as the
// satellite does not know the slots, and interference on the satellite path is
// not modeled.
//
// A frame is sent to a single receiver at a time.
//
module NtnRadio extends CellularRadio
{
    parameters:
        // Whether a frame is passed up when it starts to arrive instead of when its transmission
        // ends. A transparent satellite is an analog repeater that does not store the frame, so
        // the duration of the transmission is spent once from end to end and not on every hop.
        bool transparentRelay = default(false);
        @class(NtnRadio);
}
