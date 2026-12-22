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

package simu5g.ntn.stack;

import simu5g.ntn.phy.NtnPhyBase;
import simu5g.ntn.phy.antennamodel.IAntennaModel;
import simu5g.ntn.phy.radio.NtnRadio;
import simu5g.stack.phy.radio.CellularAntenna;

//
// The NIC of an NTN gateway or of a satellite on the feeder link, which connects
// the two.
//
module NtnFeederLinkNic
{
    parameters:
        @display("i=block/ifcard");
        string antennaModelType;                      // Type of the antenna on the feeder link
        antennaModel.frequencyBand = default("KA");
        phy.macNodeId = parent.macNodeId;
        phy.linkType = "feeder";
    gates:
        input upperLayerIn;
        output upperLayerOut;
        input radioIn @directIn;
    submodules:
        phy: NtnPhyBase {
            @display("p=150,100");
        }
        radio: NtnRadio {
            @display("p=150,200");
        }
        // where the radio is; its gain and pattern on the satellite link are those of antennaModel
        antenna: CellularAntenna {
            @display("p=250,200");
        }
        antennaModel: <antennaModelType> like IAntennaModel {
            @display("p=250,100");
        }
    connections:
        upperLayerIn --> phy.upperGateIn;
        upperLayerOut <-- phy.upperGateOut;
        phy.radioOut --> radio.upperLayerIn;
        phy.radioIn <-- radio.upperLayerOut;
        radioIn --> radio.radioIn;
}
