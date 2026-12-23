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

package simu5g.ntn.stack.rlc.am;

import simu5g.stack.rlc.am.NrRlcAmTxEntity;

//
// The transmitting side of ~NtnNrRlcAmEntity. In a satellite cell
// ntnPollRetransmitTimer and ntnMaxRtxThreshold replace t_PollRetransmit and
// maxRtxThreshold, which still apply in a terrestrial cell.
//
simple NtnNrRlcAmTxEntity extends NrRlcAmTxEntity
{
    parameters:
        @class("NtnNrRlcAmTxEntity");
        string macModule;    // Set by the enclosing entity
        string ntnBinderModule = default("ntnBinder");

        // If negative, the shortest allowed that covers the longest round trip of the cell plus
        // t_PollRetransmit, the time that the peer has to answer: 800 ms for GEO
        double ntnPollRetransmitTimer @unit(s) = default(-1s);

        // With a timer shorter than the round trip no poll is answered in time, and RLC declares a
        // radio link failure on a link without errors. It is an error, unless this is false
        bool ntnCheckPollRetransmitTimer = default(true);

        // TS 38.331, maxRetxThreshold: 1, 2, 3, 4, 6, 8, 16 or 32. In a GEO cell several status reports
        // are on their way at the same time. They name the same lost SDU, and each counts as a
        // retransmission, so a small limit is reached before the first retransmission arrives
        int ntnMaxRtxThreshold = default(32);
        maxRtxThreshold @mutable;    // Set to ntnMaxRtxThreshold in a satellite cell
}
