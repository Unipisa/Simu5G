#ifndef __SIMU5G_NTNCHANNELTESTUTIL_H_
#define __SIMU5G_NTNCHANNELTESTUTIL_H_

#include <memory>
#include <string>
#include <vector>

#include "../../unit/lib/ChannelModelTestUtil.h"
#include "simu5g/ntn/phy/INtnRadioEndpoint.h"
#include "simu5g/ntn/phy/antennamodel/IAntennaModel.h"
#include "simu5g/ntn/phy/channelmodel/NtnStochasticChannelModel.h"
#include "simu5g/ntn/phy/packet/NtnAirFrame_m.h"

namespace simu5g {
namespace ntntest {

// A radio on a satellite link, on the medium as long as it exists
class StubNtnRadio : public unittest::StubEndpoint, public INtnRadioEndpoint
{
    CellularRadioMedium *medium_;
    const IAntennaModel *antenna_;
    bool feederLink_;

  public:
    StubNtnRadio(CellularRadioMedium *medium, MacNodeId id, const IAntennaModel *antenna, bool feederLink, const inet::Coord& position)
        : medium_(medium), antenna_(antenna), feederLink_(feederLink)
    {
        nodeId = id;
        coord = position;
        txPower = antenna->getTxPower(180e3); // with numerology 0
        medium->addRadio(id, this);
    }
    ~StubNtnRadio() { medium_->removeRadio(this); }

    const IAntennaModel *getNtnAntennaModel() const override { return antenna_; }
    bool isFeederLinkRadio() const override { return feederLink_; }
};

// The parameters of the model, for a test that changes them at runtime. See ChannelModelProbe for the technique.
class NtnModelProbe
{
    struct Access : NtnStochasticChannelModel
    {
        static auto fixedLosPtr() { return &Access::fixedLos_; }
        static auto dynamicLosPtr() { return &Access::dynamicLos_; }
        static auto shadowingPtr() { return &Access::shadowing_; }
        static auto fadingPtr() { return &Access::fading_; }
        static auto highLossPtr() { return &Access::useBuildingPenetrationHighLossModel_; }
        static auto fadingMapPtr() { return &Access::fadingMap_; }
        static auto losMapPtr() { return &Access::losMap; }
    };
    NtnStochasticChannelModel *model_;

  public:
    explicit NtnModelProbe(NtnStochasticChannelModel *model) : model_(model) {}
    bool& fixedLos() { return model_->*Access::fixedLosPtr(); }
    bool& dynamicLos() { return model_->*Access::dynamicLosPtr(); }
    bool& shadowing() { return model_->*Access::shadowingPtr(); }
    bool& fading() { return model_->*Access::fadingPtr(); }
    bool& highLoss() { return model_->*Access::highLossPtr(); }
    ChannelState::LosMap& losMap() { return (model_->*Access::losMapPtr())(); }
    auto& fadingMap() { return model_->*Access::fadingMapPtr(); }
};

// A frame as it arrives at the end of a hop, between the given cell and UE
inline std::unique_ptr<NtnAirFrame> hopFrame(Direction dir, MacNodeId cell, MacNodeId ue, const IRadioEndpoint& transmitter, double txPower,
        GHz carrier, unsigned int numBands, LtePhyFrameType type = DATAPKT)
{
    auto *info = new UserControlInfo();
    info->setDirection(dir);
    info->setFrameType(type);
    info->setSourceId(dir == DL ? cell : ue);
    info->setDestId(dir == DL ? ue : cell);
    info->setTxPower(txPower);
    info->setCarrierFrequency(carrier);
    RbMap blocks;
    for (Band b = 0; b < numBands; b++)
        blocks[MACRO][b] = 1;
    info->setGrantedBlocks(blocks);
    auto frame = std::make_unique<NtnAirFrame>();
    frame->setRadioTransmitterId(const_cast<IRadioEndpoint&>(transmitter).getMacNodeId());
    frame->setStartPosition(transmitter.getCoord());
    frame->setControlInfo(info);
    return frame;
}

inline UserControlInfo *infoOf(AirFrame *frame) { return omnetpp::check_and_cast<UserControlInfo *>(frame->getControlInfo()); }

inline RadioLink hopLink(Direction dir, MacNodeId cell, IRadioEndpoint& tx, IRadioEndpoint& rx)
{
    RadioLink link;
    link.dir = dir;
    link.startTime = omnetpp::simTime();
    link.txId = tx.getMacNodeId();
    link.rxId = rx.getMacNodeId();
    link.txCoord = tx.getCoord();
    link.rxCoord = rx.getCoord();
    link.txRadio = &tx;
    link.rxRadio = &rx;
    link.linkKey = LinkKey(link.txId, link.rxId);
    link.cellId = cell;
    return link;
}

} // namespace ntntest
} // namespace simu5g

#endif
