#include "forge/Ble.h"
#ifdef ARDUINO
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLE2902.h>
#include <BLESecurity.h>
#include <Preferences.h>
#include <atomic>
#include <cstring>
namespace forge {
namespace {
constexpr char Service[]="6E400001-B5A3-F393-E0A9-E50E24DCCA9E";
constexpr char Rx[]="6E400002-B5A3-F393-E0A9-E50E24DCCA9E";
constexpr char Tx[]="6E400003-B5A3-F393-E0A9-E50E24DCCA9E";
std::atomic<bool> enabled{false}, authenticated{false}, linked{false}, restartAdv{false}, available{true}, subscribed{false}, closeRequested{false};
BLEServer* server=nullptr;
BLECharacteristic* tx=nullptr;
BLE2902* cccd=nullptr;
QueueHandle_t incoming=nullptr, outgoing=nullptr;
uint32_t pin=0, lastSend=0;
bool streaming=false;
unsigned contactCursor=0;
uint32_t contactSince=0, contactLatest=0;
class Security final : public BLESecurityCallbacks {
    uint32_t onPassKeyRequest() override { return pin; }
    void onPassKeyNotify(uint32_t) override {}
    bool onConfirmPIN(uint32_t) override { return true; }
    bool onSecurityRequest() override { return enabled.load(); }
    void onAuthenticationComplete(esp_ble_auth_cmpl_t result) override {
        authenticated.store(result.success && enabled.load());
        if (!result.success && server) server->disconnect(server->getConnId());
    }
} security;
class ServerEvents final : public BLEServerCallbacks {
    void onConnect(BLEServer*) override { linked.store(true); authenticated.store(false); subscribed.store(false); }
    void onDisconnect(BLEServer*) override {
        linked.store(false); authenticated.store(false); subscribed.store(false); restartAdv.store(true);
    }
} serverEvents;
class SubscriptionEvents final : public BLEDescriptorCallbacks {
    void onWrite(BLEDescriptor*) override {
        bool on=cccd && cccd->getNotifications();
        bool was=subscribed.exchange(on);
        if (was && !on) closeRequested.store(true);
    }
} subscriptionEvents;
class RxEvents final : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic* c) override {
        if (!enabled.load() || !authenticated.load() || !incoming) return;
        size_t n=c->getLength();
        if (!n || n > CompanionMaxFrame) return;
        CompanionFrame f{}; f.len=n; memcpy(f.bytes,c->getData(),n);
        xQueueSend(incoming,&f,0);
    }
} rxEvents;
bool loadPin() {
    Preferences p;
    if (!p.begin("forge-ble",false)) return false;
    pin=p.getUInt("pin",0);
    if (pin < 100000 || pin > 999999) {
        pin=100000 + esp_random()%900000;
        if (p.putUInt("pin",pin)!=4) { p.end(); return false; }
    }
    p.end(); return true;
}
}
bool bleEnable(bool on) {
    if (on == enabled.load()) return true;
    if (!on) {
        enabled.store(false); authenticated.store(false); subscribed.store(false);
        if (server) {
            server->getAdvertising()->stop();
            if (linked.load()) server->disconnect(server->getConnId());
        }
        if (incoming) xQueueReset(incoming);
        if (outgoing) xQueueReset(outgoing);
        streaming=false;
        return true;
    }
    if (!server) {
        if (!loadPin()) return false;
        incoming=xQueueCreate(8,sizeof(CompanionFrame));
        outgoing=xQueueCreate(16,sizeof(CompanionFrame));
        if (!incoming || !outgoing) return false;
        char deviceName[32]; snprintf(deviceName,sizeof deviceName,"MeshCore-Forge %04lX",(unsigned long)(ESP.getEfuseMac() & 0xffff));
        BLEDevice::init(deviceName);
        BLEDevice::setSecurityCallbacks(&security);
        BLEDevice::setMTU(247);
        BLESecurity sec; sec.setStaticPIN(pin); sec.setAuthenticationMode(ESP_LE_AUTH_REQ_SC_MITM_BOND);
        server=BLEDevice::createServer(); if (!server) return false;
        server->setCallbacks(&serverEvents);
        BLEService* svc=server->createService(Service);
        tx=svc->createCharacteristic(Tx,BLECharacteristic::PROPERTY_READ|BLECharacteristic::PROPERTY_NOTIFY);
        tx->setAccessPermissions(ESP_GATT_PERM_READ_ENC_MITM);
        cccd=new BLE2902(); cccd->setCallbacks(&subscriptionEvents); tx->addDescriptor(cccd);
        BLECharacteristic* rx=svc->createCharacteristic(Rx,BLECharacteristic::PROPERTY_WRITE|BLECharacteristic::PROPERTY_WRITE_NR);
        rx->setAccessPermissions(ESP_GATT_PERM_WRITE_ENC_MITM); rx->setCallbacks(&rxEvents);
        svc->start(); server->getAdvertising()->addServiceUUID(Service);
    }
    enabled.store(true); restartAdv.store(false);
    if (available.load()) server->getAdvertising()->start(); return true;
}
bool bleEnabled() { return enabled.load(); }
void bleSetAvailable(bool on) {
    if (available.exchange(on)==on || !enabled.load() || !server) return;
    if (on) { if (!linked.load()) server->getAdvertising()->start(); }
    else {
        server->getAdvertising()->stop();
        if (linked.load() && !bleConnected()) server->disconnect(server->getConnId());
    }
}
bool bleConnected() { return enabled.load() && authenticated.load() && subscribed.load(); }
uint32_t blePin() { return pin; }
bool bleQueue(const CompanionFrame& f) {
    return bleConnected() && outgoing && f.len && f.len <= CompanionMaxFrame &&
           xQueueSend(outgoing,&f,0)==pdTRUE;
}
void bleService(CompanionHost& host) {
    if (!enabled.load()) return;
    if (closeRequested.exchange(false) && linked.load() && server)
        server->disconnect(server->getConnId());
    if (restartAdv.exchange(false)) {
        if (incoming) xQueueReset(incoming);
        if (outgoing) xQueueReset(outgoing);
        streaming=false;
        if (!linked.load() && available.load() && server) server->getAdvertising()->start();
    }
    if (!bleConnected() || !incoming || !outgoing || !cccd || !cccd->getNotifications()) return;
    // Reserve two outgoing slots for the largest command response.
    if (streaming && uxQueueSpacesAvailable(outgoing)>=2) {
        Contact c{}; bool found=false;
        while (contactCursor<host.contactCount()) {
            if (host.contactAt(contactCursor++,c) && c.lastModified>contactSince) {
                if (c.lastModified>contactLatest) contactLatest=c.lastModified;
                bleQueue(companionContact(c)); found=true; break;
            }
        }
        if (!found) {
            CompanionFrame end{}; end.len=5; end.bytes[0]=4;
            for (unsigned i=0;i<4;++i) end.bytes[i+1]=uint8_t(contactLatest>>(8*i));
            bleQueue(end); streaming=false;
        }
    }
    if (!streaming && uxQueueSpacesAvailable(outgoing)>=2) {
        CompanionFrame f{}, replies[2];
        if (xQueueReceive(incoming,&f,0)==pdTRUE) {
            unsigned count=companionCommand(host,f.bytes,f.len,replies);
            if (f.bytes[0]==4 && replies[0].bytes[0]==2) {
                streaming=true; contactCursor=0; contactLatest=0; contactSince=0;
                if (f.len>=5) for (unsigned i=0;i<4;++i) contactSince |= uint32_t(f.bytes[i+1])<<(8*i);
            }
            for (unsigned i=0;i<count;++i) bleQueue(replies[i]);
        }
    }
    if (uint32_t(millis()-lastSend)>=60) {
        CompanionFrame f{};
        if (xQueueReceive(outgoing,&f,0)==pdTRUE) {
            tx->setValue(f.bytes,f.len); tx->notify(); lastSend=millis();
        }
    }
}
}
#endif
