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

package simu5g.ntn.nodes;

//
// Passes the frames between the two sides of an NTN gateway or of a satellite,
// and registers the node with the ~NtnBinder.
//
simple NtnRelay
{
    parameters:
        int macNodeId;                            // Id of the node (set by the node)
        string ntnBinderModule = default("ntnBinder");
        double relayDelay @unit(s) = default(0s); // Time a frame takes to cross the node, besides that of its reception
        @display("i=block/downarrow");
    gates:
        input leftNicIn;
        output leftNicOut;
        input rightNicIn;
        output rightNicOut;
}
