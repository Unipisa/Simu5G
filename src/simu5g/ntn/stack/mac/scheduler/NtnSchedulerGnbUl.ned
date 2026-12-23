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

package simu5g.ntn.stack.mac.scheduler;

import simu5g.stack.mac.scheduler.NrSchedulerGnbUl;

//
// The uplink scheduler of ~NtnNrMacGnb. It is ~NrSchedulerGnbUl, except that
// in a satellite cell a UE gets no grant for new data while the grants that it
// already has take all of its H-ARQ processes, and for the grants that respond to
// a random access:
//
//  - they have a fixed, robust MCS. The channel of the UE may be unknown, and the
//    loss of the transmission costs a round trip;
//  - the UE gets no other grant on the carrier in the same slot;
//  - a request for which there are no resource blocks left waits for the next slot,
//    as the UE would find out only after a round trip.
//
simple NtnSchedulerGnbUl extends NrSchedulerGnbUl
{
    parameters:
        @class("NtnSchedulerGnbUl");
}
