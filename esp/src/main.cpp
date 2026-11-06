#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <WiFiUdp.h>
#include <stdio.h>
#include "IPAddress.h"
#include "config.h"
#include "crypto.hpp"
#include <AddrList.h>

WiFiServer server(CONFIG_PORT);
WOLCrypto crypto;

void startWifi();
void sendWol();

void setup() {
    // initialize LED digital pin as an output.
    pinMode(LED_BUILTIN, OUTPUT);
    Serial.begin(9600);

    crypto.init(CONFIG_KEY, sizeof(CONFIG_KEY));

    startWifi();
    puts("wifi connected\n");
    server.begin();
    printf("Listening on port %d\nAddresses:", WiFi.localIP().toString().c_str(), CONFIG_PORT);

    for (auto a: addrList)
        puts(a.addr().toString().c_str());


    // 1 == LED off (?!)
    digitalWrite(LED_BUILTIN, 1);
}

void loop() {
    WiFiClient client = server.accept();
    if (!client) {
        delay(1);
        return;
    }
    digitalWrite(LED_BUILTIN, 0);
    puts("client ready");

    // the client is connected - send the challenge
    uint8_t challenge[CHALLENGE_LEN];
    crypto.getChallenge(challenge);

    client.write(challenge, sizeof(challenge));
    client.flush();

    auto timeoutMillis = millis() + 1000;
    while (client.available() < RESPONSE_LEN) {
        delay(1);
        if (millis() > timeoutMillis) {
            puts("challenge reply timeout");
            client.stop();
            digitalWrite(LED_BUILTIN, 1);
            return;
        }
    }

    uint8_t response[RESPONSE_LEN];
    auto len = client.read(response, sizeof(response));
    if (len == RESPONSE_LEN && crypto.verifyChallenge(challenge, response) == true) {
        // ok
        sendWol();
        client.write((uint8_t*)"\nOK\n", 4);
    } else {
        // not ok
        client.write((uint8_t*)"\nNO\n", 4);
    }

    digitalWrite(LED_BUILTIN, 1);
    client.flush();
    client.stop();
    puts("client disconnected\n");
}


void startWifi() {
    WiFi.begin(CONFIG_WIFI_SSID, CONFIG_WIFI_PASSWORD);

    int8_t recheckCount = 30;
    while (WiFi.status() != WL_CONNECTED) {
        delay(1000);
        if (--recheckCount <= 0) {
            puts("Connection timeout, resetting\n");
            ESP.reset();
        }

        puts("Not connected, still waiting...");
    }
}

void sendWol() {
    WiFiUDP udp;
    byte preamble[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

    udp.beginPacket(WiFi.broadcastIP(), 9);
    udp.write(preamble, sizeof(preamble));
    for (uint8 i = 0; i < 16; i++) {
        udp.write(CONFIG_TARGET_MAC, sizeof(CONFIG_TARGET_MAC));
    }
    udp.endPacket();
}
