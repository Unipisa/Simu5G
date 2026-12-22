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

#include "simu5g/ntn/phy/medium/NtnRadioMedium.h"

#include "simu5g/ntn/phy/INtnRadioEndpoint.h"
#include "simu5g/ntn/phy/channelmodel/NtnStochasticChannelModel.h"
#include "simu5g/ntn/phy/packet/NtnAirFrame_m.h"
#include "simu5g/stack/phy/channelmodel/IRadioEndpoint.h"

namespace simu5g {

using namespace omnetpp;

Define_Module(NtnRadioMedium);

void NtnRadioMedium::initialize(int stage)
{
    CellularRadioMedium::initialize(stage);
    if (stage == inet::INITSTAGE_LOCAL)
        ntnBinder.reference(this, "ntnBinderModule", true);
}

void NtnRadioMedium::addRadio(MacNodeId nodeId, IRadioEndpoint *radio, cModule *radioModule)
{
    Enter_Method("addRadio");
    auto *ntnRadio = dynamic_cast<INtnRadioEndpoint *>(radio);
    if (ntnRadio == nullptr || !ntnRadio->isFeederLinkRadio()) {
        CellularRadioMedium::addRadio(nodeId, radio, radioModule);
        return;
    }

    if (nodeId == NODEID_NONE || !feederRadios.emplace(nodeId, radio).second)
        throw cRuntimeError("NtnRadioMedium::addRadio(): node id %d is invalid or already has a radio on the feeder link", (int)num(nodeId));
    CellularRadioMedium::addRadio(NODEID_NONE, radio, radioModule);
}

void NtnRadioMedium::removeRadio(IRadioEndpoint *radio)
{
    // NOTE: called also from the destructor of the radio, when it is no INtnRadioEndpoint any more
    Enter_Method("removeRadio");
    for (auto it = feederRadios.begin(); it != feederRadios.end(); ++it) {
        if (it->second == radio) {
            feederRadios.erase(it);
            for (const auto& entry : radioModules)
                if (entry.radio == radio) {
                    CellularRadioMedium::removeRadio(radio);
                    break;
                }
            return;
        }
    }
    CellularRadioMedium::removeRadio(radio);
}

IRadioEndpoint *NtnRadioMedium::findRadioOnLink(MacNodeId nodeId, bool feederLink) const
{
    if (!feederLink)
        return findRadio(nodeId);
    auto it = feederRadios.find(nodeId);
    return it == feederRadios.end() ? nullptr : it->second;
}

NtnStochasticChannelModel *NtnRadioMedium::getNtnChannelModel(GHz carrierFrequency, bool feederLink) const
{
    const char *name = feederLink ? "ntnFeederChannelModel" : "ntnServiceChannelModel";
    for (int i = 0; i < par("numCarriers").intValue(); i++) {
        auto *model = check_and_cast<NtnStochasticChannelModel *>(getSubmodule(name, i));
        if (model->getCarrierFrequency() == carrierFrequency)
            return model;
    }
    return nullptr;
}

ChannelModelBase *NtnRadioMedium::getWhatIfChannelModel(IRadioEndpoint *receiver, const CellularTransmission& transmission) const
{
    if (ntnBinder->getGnbAssociation(transmission.cellId) == nullptr)
        return CellularRadioMedium::getWhatIfChannelModel(receiver, transmission);

    ChannelModelBase *channelModel = getNtnChannelModel(transmission.carrierFrequency, transmission.direction == UL);
    if (channelModel == nullptr)
        throw cRuntimeError("NtnRadioMedium::getWhatIfChannelModel(): the network has no carrier at %g GHz", transmission.carrierFrequency.get());
    return channelModel;
}

bool NtnRadioMedium::isReceptionPossible(const NtnAirFrame *frame, bool feederLink) const
{
    return findRadioOnLink(frame->getRadioTransmitterId(), feederLink) != nullptr && findRadio(frame->getCellId()) != nullptr;
}

std::vector<double> NtnRadioMedium::computeReceptionRsrp(IRadioEndpoint *receiver, AirFrame *frame)
{
    auto *ntnRadio = dynamic_cast<INtnRadioEndpoint *>(receiver);
    if (ntnRadio == nullptr || dynamic_cast<NtnAirFrame *>(frame) == nullptr)
        return CellularRadioMedium::computeReceptionRsrp(receiver, frame);

    GHz carrierFrequency = check_and_cast<UserControlInfo *>(frame->getControlInfo())->getCarrierFrequency();
    ChannelModelBase *channelModel = getNtnChannelModel(carrierFrequency, ntnRadio->isFeederLinkRadio());
    if (channelModel == nullptr)
        throw cRuntimeError("NtnRadioMedium::computeReceptionRsrp(): the network has no carrier at %g GHz", carrierFrequency.get());
    return channelModel->computeReceptionRsrp(receiver, frame);
}

} // namespace simu5g
