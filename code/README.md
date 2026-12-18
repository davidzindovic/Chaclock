Za nalaganje kode se uporabi modul s 6 pinskim kablom, kjer ESP12 dev board deluje kot TTL pretvornik (Reset, Tx, Rx, Gnd, 3V3, D3 za reset post flash).

Arduino IDE verzija = 1.8.19
Board = NodeMCU 0.9 (ESP-12 Module)

Potreben CH341 driver V3.5 (starejši). V primeru težav: Priklopiš TTL converter, odstraniš v Device Manager driver, namestiš driver iz primerne mape tega repozitorija, nato flashaš spet.
