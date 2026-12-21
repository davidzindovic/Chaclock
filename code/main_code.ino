/*
Navodila za uporabo:
Poveži napravo na napajanje in se poveži na "Začasni wifi" omrežje, za katerega velja
geslo "wifi geslo". To lahko storiš na računalniku ali pa telefonu. Za tem na
izbrani napravi odpri brskalnik (npr. Google Chrome, Safari...) in v iskalno vrstico 
na vrhu vtipkaj 192.168.4.1. Odpre se spletna stran, kjer vneseš ime (SSID) domačega
wifi omrežja in geslo (PASSWORD). Nato pritisni gumb "oddaj". Za tem se naprava
ponastavi in začne normalno obratovati. Navedeni postopek bo potrebno ponoviti samo,
če zamenjaš domači wifi.
*/


//side note:
//19.10 --> preveri pozicije led za center animacijo; dodana rdeča
//20.10 --> popravljena barva sredine in minute switch. Preveri prekrivanje min in ur ter hour switch funk. Preveri center fade animation in naredi deepsleep v reset func
//21.10 --> popravljen bump od fade_Steps, mogoče popravljen center animation. Preveri animation ob prekrivanju led_h in led_min(delno popravljeno, potreben preizkus). Zakomentiran if(devetine>3).
//22.10 --> testiran minute v hour animation, potrebno popravit iz skupne ure v min in h, ker h tripa in rata bel. Potrebno popraviti center gradient fade devetin. Ugotovi deepsleep (n-krat 60min?)
//23.10 --> popravljen center animation fade, edino potrebno poskusit prehod barvnih dvojic. Glej to do za 22.10
//24.10 --> popravljen center fade_steps orientation, popravljen prehod iz skupne ure v min in h. Za narest spanec in wakeup ure.
//25.10 --> ugotovljeno da deepsleep odpade zaradi hw omejitve. preizkušeno delovanje, popravljen loop pri center fade animaciji. Vprašanje sočasne zamenjave kazalcev in center fadea (21:45:00)
//26.10 --> popravljen poseben primer (premaknjeni naslovi fade animacije). Hour fade za popravit
//27.10 --> hour fade popravljen, vendar najden nov nenavaden primer (12:59:55). Preglej še enkrat center_fade animacije (barve bile napačne)
//28.10 --> popravlje posebe primer (12:59:55), spremenjena barva zelene na čisto zeleno. Urejen hour fade animation in izpiljena funkcija center fadea (spremembe pri uporabi spremenljivke "f"). 
//          Na koncu fadeou namest flaga za "f" dodan clear pa konec prekinitve. Prekinitev=1 dodan k animaciji za ure. Vsem fadeom dodana vrsta za minute_prej, ki se tudi uporabi, pa spremenjen mal pogoj pr prekinitvi.
//01.11 --> Popravljena napaka hour_fadea. Dodan feature, da se v primeru spremembe barve min kazalca to zgodi preko animacije time_switch_color_picker_animation. Usposobljen in testiran primer (7:44:55), ko se izvede, 
//          sprememba gradienta,barve,kazalca. Zaradi potrebe po novi funkciji so bile dodane 3 nove spremenljivke z zač. tsca
//10.11 --> dobil prvi avto, zakomentirani vsi //Serial
//18.11 --> popravil meje main_fade (ko je ura bila enaka barvni meji je bil gradient prazen). Dodelan/omejen fade gradienta, da ne zbeži ven iz<8 (le pri 3 funk. urihti ostale!!!);
//          probi pleksi za difuser, da ne bo rdečih krogcov; popravljena pozicija prekinitev=0 (dodane na konc time_switch funk);
#include "NTPClient.h"
#include "ESP8266WiFi.h"
#include "WiFiUdp.h"
#include <Adafruit_NeoPixel.h>
#include <ESP8266HTTPClient.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <EEPROM.h>

#define LED_PIN 12 //GPIO12 (na ploščah NodeMCU/Wemos se imenuje D6; številka deluje na vseh ploščah)
#define LED_ON_PIN 12
int LED_NUM=21;
int FADE_STEPS=3;
Adafruit_NeoPixel pixels(LED_NUM, LED_PIN, NEO_GRB + NEO_KHZ800);

//definiranje casovnih meja v minutah
float red=360.0;
float orange=535.0; /*unsigned long ORANGE=0xff7f00;*/
float yellow=710.0;
float green=885.0;
float cyan=1060.0;
float blue=1235.0;
float purple=1410.0;

//wifi;
int i = 0;
int statusCode;
const char *ssid = "Ambientalna ura";
const char *password = "lesena_urca";
boolean connection;
String st;
String content;

bool testWifi(void);
void launchWeb(void);
void setupAP(void);

ESP8266WebServer server(80); //strežnik za začetno nastavitev wifija (samo v načinu dostopne točke)
ESP8266WebServer web(80);    //strežnik za upravljanje s telefona (ko je ura povezana na domači wifi)

bool led_vklopljena=true;     //false = ura je ugasnjena na daljavo (LED ne svetijo)
bool kontrola_zagnana=false;
bool cas_nastavljen=false;
bool ntp_zagnan=false;
const int EEPROM_LED_STANJE=100; //bajti 0-95 so wifi podatki; 1 = vklopljeno, 2 = izklopljeno
//urnik (bajti 101-105): 101 = omogočen (1), 102/103 = začetek ura/minuta, 104/105 = konec ura/minuta
bool urnik_omogocen=false;
int urnik_od=7*60;   //minute od polnoči (privzeto 7:00)
int urnik_do=23*60;  //privzeto 23:00
bool prej_aktivna=true;
int svetlost=100; //svetlost v odstotkih (5-100), shranjena v EEPROM bajt 106
bool bil_povezan=true;

//delay(), ki med čakanjem sproti streže spletno stran in mDNS (animacije imajo veliko delay(50) in bi sicer
//blokirale strežnik, zato se stran odzove počasi ali sploh ne). Makro je definiran PO tej funkciji.
void moj_delay(unsigned long ms)
{
  unsigned long t=millis();
  while(true)
  {
    if(kontrola_zagnana){web.handleClient();MDNS.update();}
    unsigned long d=millis()-t;
    if(d>=ms) break;
    delay((ms-d)>5?5:(ms-d)); //pravi delay (makro še ni definiran)
  }
}
#define delay(x) moj_delay(x)
//

int ure,minute,sekunde,cajt,fade_time,n,led_min,led_h,minute_prej,ure_prej,minute_pred_resetom;
int q=0,w,j,k;
int w_set,j_set,k_set;
uint32_t cas,cas_odvzema=0; 
int devetine_old, devetine;
uint32_t cass=0;
float kolicnik;int a=0;int f=0;//a=experiment variable za fade fade-a; f=experiment variable za preklop med fix gradientom in fade animationom
/*Color orange = Color(255,127,0);
Color yellow=Color(255,255,0);*/
//int zacetek_dneva=25200; //7:00
//int konec_dneva=82800;//23:00 - resetiramo millis tako, da ob zac. dneva resetiramo esp
int zajem_casa=1;
const long utcOffsetInSeconds = 0; //NTP vrne UTC; zamik (CET/CEST) izračunamo sami glede na datum
//int spanec=0;
int prekinitev=0;//prekinitev je za to da se pri animaciji cas ne osvezi prezgodaj
int tsca=0;//T.S.C.A=time_switch_color_animation||spremenljivka za lep prehod med barvami minutnega kazalca pri funk time_switch_color_picker()
int tsca_prej=0;//za beleženj spremembe stanja spremenljivke tsca
int tsca_temp=0;//flag za preprečevanje utripanje osrednjega gradienta


WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", utcOffsetInSeconds);
//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

bool testWifi(void)
{
  int c = 0;
  //Serial.println("Waiting for Wifi to connect");
  while ( c < 20 ) {
    if (WiFi.status() == WL_CONNECTED)
    {
      return true;
    }
    delay(500);
    //Serial.print("*");
    c++;
  }
  //Serial.println("");
  //Serial.println("Connect timed out, opening AP");
  return false;
}

void launchWeb()
{
  //Serial.println("");
  if (WiFi.status() == WL_CONNECTED){}
    //Serial.println("WiFi connected");
  //Serial.print("Local IP: ");
  //Serial.println(WiFi.localIP());
  //Serial.print("SoftAP IP: ");
  //Serial.println(WiFi.softAPIP());
  createWebServer();
  // Start the server
  server.begin();
  //Serial.println("Server started");
}

void setupAP(void)
{
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);
  int n = WiFi.scanNetworks();

   //Serial.println("");
  st = "<ol>";
  for (int i = 0; i < n; ++i)
  {
    // Print SSID and RSSI for each network found
    st += "<li>";
    st += WiFi.SSID(i);
    st += " (";
    st += WiFi.RSSI(i);

    st += ")";
    st += (WiFi.encryptionType(i) == ENC_TYPE_NONE) ? " " : "*";
    st += "</li>";
  }
  st += "</ol>";
  delay(100);
  WiFi.softAP(ssid, password);
  IPAddress IP = WiFi.softAPIP();
//  WiFi.localIP(192,168,4,1);
  //Serial.println("Initializing_softap_for_wifi credentials_modification");
  launchWeb();
  //Serial.println("over");
}

void createWebServer(){
  
    server.on("/", []() {

      IPAddress ip = WiFi.softAPIP();
      String ipStr = String(ip[0]) + '.' + String(ip[1]) + '.' + String(ip[2]) + '.' + String(ip[3]);
      content = "<!DOCTYPE HTML>\r\n<html>Welcome to Wifi Credentials Update page";
      content += "<form action=\"/scan\" method=\"POST\"><input type=\"submit\" value=\"scan\"></form>";
      content += ipStr;
      content += "<p>";
      content += st;
      content += "</p><form method='get' action='setting'><label>Ime vašega WiFi omrežja: </label><input name='ssid' length=32>";
      content += "<input name='pass' length=64><input type='submit'></form>"; //če ne dela dej to vrsto k ta zgornji nazaj
      content += "</html>";
      server.send(200, "text/html", content);
    });
    server.on("/scan", []() {
      //setupAP();
      IPAddress ip = WiFi.softAPIP();
      String ipStr = String(ip[0]) + '.' + String(ip[1]) + '.' + String(ip[2]) + '.' + String(ip[3]);

      content = "<!DOCTYPE HTML>\r\n<html>go back";
      server.send(200, "text/html", content);
    });

    server.on("/setting", []() {
      String qsid = server.arg("ssid");
      String qpass = server.arg("pass");
      if (qsid.length() > 0 && qpass.length() > 0) {
        //Serial.println("clearing eeprom");
        for (int i = 0; i < 96; ++i) {
          EEPROM.write(i, 0);
        }
        //Serial.println(qsid);
        //Serial.println("");
        //Serial.println(qpass);
        //Serial.println("");

        //Serial.println("writing eeprom ssid:");
        for (int i = 0; i < qsid.length(); ++i)
        {
          EEPROM.write(i, qsid[i]);
          //Serial.print("Wrote: ");
          //Serial.println(qsid[i]);
        }
        //Serial.println("writing eeprom pass:");
        for (int i = 0; i < qpass.length(); ++i)
        {
          EEPROM.write(32 + i, qpass[i]);
          //Serial.print("Wrote: ");
          //Serial.println(qpass[i]);
        }
        EEPROM.commit();

        content = "{\"Success\":\"saved to eeprom... reset to boot into new wifi\"}";
        statusCode = 200;
        ESP.reset();
      } else {
        content = "{\"Error\":\"404 not found\"}";
        statusCode = 404;
        //Serial.println("Sending 404");
      }
      server.sendHeader("Access-Control-Allow-Origin", "*");
      server.send(statusCode, "application/json", content);

    });
  }

void wifi_temporary()
{
  //refresha cajt
//Serial.println("Reading EEPROM ssid");

  String esid;
  for (int i = 0; i < 32; ++i)
  {
    esid += char(EEPROM.read(i));
  }
  //Serial.println();
  //Serial.print("SSID: ");
  //Serial.println(esid);
  //Serial.println("Reading EEPROM pass");

  String epass = "";
  for (int i = 32; i < 96; ++i)
  {
    epass += char(EEPROM.read(i));
  }
  //Serial.print("PASS: ");
  //Serial.println(epass);


  WiFi.begin(esid.c_str(), epass.c_str());
  if (testWifi())
  {
    //Serial.println("Succesfully Connected!!!");
    connection=1;
    return;
  }
  else
  {
    //Serial.println("Turning the HotSpot On");
    //launchWeb();
    connection=0;
    setupAP();// Setup HotSpot
  }

  //Serial.println();
  //Serial.println("Waiting.");
  int test=0;
  while ((WiFi.status() != WL_CONNECTED))
  {//if(test>=10){wifi_temporary();}
    //Serial.print(".");
    //delay(100);
    // -------- program za idle/waiting for connection animacijo -------
    for(int p=0;p<255;p*3){p++;
        for(int u=0;u<21;u++){
          pixels.setPixelColor(u,pixels.Color(p,p,p));
        }
        if(WiFi.status() == WL_CONNECTED)break;
        pixels.show();
        delay(10);
        pixels.clear();
    }
        for(int p=255;p>0;p/3){p--;
        for(int u=0;u<21;u++){
          pixels.setPixelColor(u,pixels.Color(p,p,p));
        }
        if(WiFi.status() == WL_CONNECTED)break;
        pixels.show();
        delay(10);
        pixels.clear();
    }
    server.handleClient();
    test++;
  }
/*timeClient.begin();

timeClient.update();
delay(10);
ure = timeClient.getHours();
minute = timeClient.getMinutes();
sekunde = timeClient.getSeconds();*/
delay(10);
//povezava je vzpostavljena (po nastavitvi prek dostopne točke): ugasni dostopno točko, wifi ostane povezan
connection=1;
WiFi.softAPdisconnect(true);
server.stop();
}


//~~~~ poletni/zimski čas (EU: od zadnje nedelje v marcu do zadnje nedelje v oktobru, ob 01:00 UTC) ~~~~
long dnevi_od_datuma(int y,int m,int d) //dnevi od 1.1.1970
{
  y-=(m<=2);
  long era=(y>=0?y:y-399)/400;
  long yoe=y-era*400;
  long doy=(153*(m+(m>2?-3:9))+2)/5+d-1;
  long doe=yoe*365+yoe/4-yoe/100+doy;
  return era*146097+doe-719468;
}

int zadnja_nedelja(int y,int m) //dan v mesecu (marec/oktober imata 31 dni)
{
  long dn=dnevi_od_datuma(y,m,31);
  int dow=(dn+4)%7; //0=nedelja (1.1.1970 je bil četrtek)
  return 31-dow;
}

long zamik_cez_leto(unsigned long utc) //vrne 3600 (CET) ali 7200 (CEST)
{
  long dnevi=utc/86400;
  int y=1970+dnevi/365;
  while(dnevi_od_datuma(y,1,1)>dnevi) y--;
  while(dnevi_od_datuma(y+1,1,1)<=dnevi) y++;
  unsigned long zacetek=(unsigned long)dnevi_od_datuma(y,3,zadnja_nedelja(y,3))*86400UL+3600UL;
  unsigned long konec=(unsigned long)dnevi_od_datuma(y,10,zadnja_nedelja(y,10))*86400UL+3600UL;
  return (utc>=zacetek && utc<konec)?7200:3600;
}

void nastavi_cas_iz_ntp()
{
  unsigned long utc=timeClient.getEpochTime();
  unsigned long lokalno=utc+zamik_cez_leto(utc);
  ure=(lokalno%86400UL)/3600;
  minute=(lokalno%3600UL)/60;
  sekunde=lokalno%60;
}

bool led_aktivna() //ali LED trenutno smejo svetiti (ročni vklop in urnik)
{
  if(!led_vklopljena) return false;
  if(!urnik_omogocen || !cas_nastavljen) return true;
  int t=ure*60+minute;
  if(urnik_od==urnik_do) return true;
  if(urnik_od<urnik_do) return (t>=urnik_od && t<urnik_do);
  return (t>=urnik_od || t<urnik_do); //okno čez polnoč, npr. 18:00-06:00
}

String cas_v_niz(int min_od_polnoci)
{
  int h=min_od_polnoci/60,m=min_od_polnoci%60;
  return String(h<10?"0":"")+String(h)+":"+String(m<10?"0":"")+String(m);
}

int niz_v_cas(String a,int privzeto) //"HH:MM" -> minute od polnoči
{
  int d=a.indexOf(':');
  if(d<1) return privzeto;
  int h=a.substring(0,d).toInt(),m=a.substring(d+1).toInt();
  if(h<0||h>23||m<0||m>59) return privzeto;
  return h*60+m;
}

void shrani_urnik()
{
  EEPROM.write(101,urnik_omogocen?1:2);
  EEPROM.write(102,urnik_od/60);EEPROM.write(103,urnik_od%60);
  EEPROM.write(104,urnik_do/60);EEPROM.write(105,urnik_do%60);
  EEPROM.commit();
}

void preberi_urnik()
{
  urnik_omogocen=(EEPROM.read(101)==1);
  int oh=EEPROM.read(102),om=EEPROM.read(103),kh=EEPROM.read(104),km=EEPROM.read(105);
  if(oh<=23&&om<=59&&kh<=23&&km<=59){urnik_od=oh*60+om;urnik_do=kh*60+km;}
}

void nastavi_svetlost(int pct,bool shrani)
{
  if(pct<5) pct=5;
  if(pct>100) pct=100;
  svetlost=pct;
  pixels.setBrightness((255*pct)/100);
  if(shrani){EEPROM.write(106,pct);EEPROM.commit();}
}

void preberi_svetlost()
{
  int v=EEPROM.read(106);
  nastavi_svetlost((v>=5&&v<=100)?v:100,false);
}

String kontrolna_stran()
{
  String h="<!DOCTYPE HTML><html><head><meta charset='utf-8'>";
  h+="<meta name='viewport' content='width=device-width,initial-scale=1'><title>Ambientalna ura</title>";
  h+="<style>body{font-family:sans-serif;text-align:center;margin:0;padding:24px;background:#222;color:#eee}";
  h+="button{font-size:1.6em;padding:22px 0;width:100%;max-width:340px;border:0;border-radius:14px;margin:10px 0;color:#fff}";
  h+=".on{background:#2e8b57}.off{background:#b03a3a}</style></head><body>";
  h+="<h2>Ambientalna ura</h2>";
  h+="<p>Čas: ";
  h+=String(ure)+":"+(minute<10?"0":"")+String(minute);
  h+="<br>Stanje: ";
  if(!led_vklopljena) h+="ugasnjena (ročno)";
  else if(!led_aktivna()) h+="ugasnjena (izven urnika)";
  else h+="sveti";
  h+="</p>";
  h+="<form method='POST' action='/vklop'><button class='on'>Vklopi</button></form>";
  h+="<form method='POST' action='/izklop'><button class='off'>Izklopi</button></form>";
  h+="<hr><h3>Svetlost</h3><form method='POST' action='/svetlost'>";
  h+="<input type='range' name='s' min='5' max='100' value='"+String(svetlost)+"' style='width:90%;max-width:340px' onchange='this.form.submit()'>";
  h+="<p>"+String(svetlost)+" %</p></form>";
  h+="<hr><h3>Urnik</h3><form method='POST' action='/urnik'>";
  h+="<p><label><input type='checkbox' name='om' value='1'";
  h+=urnik_omogocen?" checked":"";
  h+="> Uporabi urnik</label></p>";
  h+="<p>Prižgi ob: <input type='time' name='od' value='"+cas_v_niz(urnik_od)+"'></p>";
  h+="<p>Ugasni ob: <input type='time' name='do' value='"+cas_v_niz(urnik_do)+"'></p>";
  h+="<button class='on'>Shrani urnik</button></form>";
  h+="</body></html>";
  return h;
}

void nastavi_led(bool vklop)
{
  led_vklopljena=vklop;
  EEPROM.write(EEPROM_LED_STANJE,vklop?1:2);
  EEPROM.commit();
}

void zazeni_kontrolo()
{
  web.on("/", HTTP_GET, []() { web.send(200, "text/html", kontrolna_stran()); });
  web.on("/vklop", HTTP_POST, []() { nastavi_led(true); web.sendHeader("Location","/"); web.send(303,"text/plain",""); });
  web.on("/izklop", HTTP_POST, []() { nastavi_led(false); web.sendHeader("Location","/"); web.send(303,"text/plain",""); });
  web.on("/svetlost", HTTP_POST, []() {
    nastavi_svetlost(web.arg("s").toInt(),true);
    web.sendHeader("Location","/"); web.send(303,"text/plain","");
  });
  web.on("/urnik", HTTP_POST, []() {
    urnik_omogocen=(web.arg("om")=="1");
    urnik_od=niz_v_cas(web.arg("od"),urnik_od);
    urnik_do=niz_v_cas(web.arg("do"),urnik_do);
    shrani_urnik();
    web.sendHeader("Location","/"); web.send(303,"text/plain","");
  });
  web.begin();
  if(MDNS.begin("chaclock")){MDNS.addService("http","tcp",80);} //dostop: http://chaclock.local
  kontrola_zagnana=true;
}

bool spletni_cas()
{
  if(WiFi.status()!=WL_CONNECTED)
  {
    if(cas_nastavljen) return false; //izpad routerja: ura teče naprej, osvežitev čez 5 min (wifi se sam poveže nazaj)
    wifi_temporary();
  }
  if(!kontrola_zagnana) zazeni_kontrolo();
  if(!ntp_zagnan){timeClient.begin();ntp_zagnan=true;}
  int poskusi=cas_nastavljen?1:5;
  for(int i=0;i<poskusi;i++)
  {
    if(timeClient.forceUpdate()){nastavi_cas_iz_ntp();cas_nastavljen=true;return true;}
    delay(200);
  }
  return false;
}




void setup() {

//if(EEPROM.read(0)>0&&EEPROM.read(0)<6){spanec();} //ponavlja spanec do 5:30
//spanec=0;

//Serial.begin(115200);
pixels.begin();
WiFi.persistent(false);          //ne piši wifi nastavitev v flash ob vsakem zagonu
WiFi.mode(WIFI_STA);             //brez ostanka dostopne točke v načinu AP+STA
WiFi.setSleepMode(WIFI_NONE_SLEEP); //brez modemskega spanja: naprava je vedno dosegljiva
WiFi.setAutoReconnect(true);
WiFi.disconnect();
EEPROM.begin(512); //Initialasing EEPROM
led_vklopljena=(EEPROM.read(EEPROM_LED_STANJE)!=2); //spomni se stanja po izpadu elektrike
preberi_urnik();
preberi_svetlost();
delay(10);
//led_min=15;led_h=17;
//for(int c=0;c<10;c++)
//{blue_purple_fade(c);}
//delay(30000);
//wifi_temporary();
}


void loop() {
  ura();
  bool aktivna=led_aktivna();
  if(!aktivna && prej_aktivna){pixels.clear();pixels.show();} //pravkar ugasnjeno (ročno ali po urniku)
  prej_aktivna=aktivna;
  if(q==1 && aktivna){
    pixels.show();delay(1);pixels.clear();
  }
  else{q=0;}
  if(kontrola_zagnana){
    bool je_povezan=(WiFi.status()==WL_CONNECTED);
    if(je_povezan && !bil_povezan){MDNS.notifyAPChange();} //po ponovni povezavi osveži mDNS
    bil_povezan=je_povezan;
    web.handleClient();MDNS.update();
  }
  while(connection!=1){yield();}
}

void ura()
{ led_min=minute/5+9;
    //if(ure>12){ure-=12;}
    led_h=ure-1+9;
    if(led_h>20){led_h=led_h-12;}
    if(led_min>20){led_min-=12;}
  if(zajem_casa==1){
    if(!spletni_cas() && !cas_nastavljen){cas_odvzema=millis()-290000UL;} //prvi čas še ni prejet: ponovi čez ~10 s
    zajem_casa=0;
  }
  cas=millis();
  if((cas-cass)>=1000){cass=cas;sekunde++;}
  //if (cas>=1000){ sekunde = sekunde + cas;cas=0;}//mozno da pri teh ifih vseeno gre v led ura, če se npr. izvede vrhni if
  if (sekunde>=60){minute++;sekunde=0;if(led_aktivna())time_switch_minute();}
  if (cas-cas_odvzema>300000){cas_odvzema=cas;zajem_casa=1;}
  if (minute==60){ure++;minute=0;if(led_aktivna())time_switch_ure();/*zajem_casa=1;*/}//začasno zakomentiran refresh ob vsaki uri, ker se itak refresha na 5 min
  //if (minute-minute_pred_resetom>=10){minute_pred_resetom=minute;wifi_temporary();}
  else if (ure==24){ure=0;}
  else
  {
    ////Serial.println("|||||||izvedla se bo led ura||||||||");
    if(led_aktivna())led_ura();
  }
  cajt=(ure*3600)+minute*60+sekunde;
 // if(cajt=>konec_dneva){fade_out_loop();}
 // if(cajt=>zacetek_dneva){fade_in_loop();}
  //if(ure==3&&minute==33&&sekunde==33){ESP.reset();}
  //else if(ure==3&&minute==33&&sekunde==34){ESP.reset();} //dva za vsak slucaj ce se zgodi time dilation
  //Serial.print("Ure:  ");
  //Serial.print(ure);
  //Serial.print("  ");
  //Serial.print("Minute:  ");
  //Serial.print(minute);
  //Serial.print("  ");
  //Serial.print("Sekunde:  ");
  //Serial.println(sekunde);
}

void led_ura()
{
    led_min=minute/5+9;
    //if(ure>12){ure-=12;}
    led_h=ure-1+9;
    if(led_h>20){led_h=led_h-12;}
    if(led_min>20){led_min-=12;}
    main_fade();
    ////Serial.print("|||f= ");
    if(f==0){
    ////Serial.println(f);  
    //Serial.print("Led Ura");
    //Serial.print("    Ure: ");
    //Serial.print(led_h);
      if(led_min!=led_h){
    //Serial.print("  Minute: ");
    //Serial.print(led_min);
    //Serial.print("   w:");//Serial.print(w);//Serial.print("    j:");//Serial.print(j);//Serial.print("     k:");//Serial.println(k);
    pixels.setPixelColor(led_min, pixels.Color(w,j,k));
    pixels.setPixelColor(led_h, pixels.Color(255,255,255));}//poglej če bi se barve kazalcev spreminjale
  else{pixels.setPixelColor(led_min, pixels.Color(255-w,255-j,255-k));}
    }
  q=1;
}



void time_switch_minute()//fade out/in za min -------------- ta thing lowkey kinda ne dela
{//samo setas color pr obeh, zato je pri običnih kazalcih else, da preprosto drži uro ko fade ni poterben
  //if((minute==0)||(minute==5)||(minute==10)||(minute==15)||(minute==20)||(minute==25)||(minute==30)||(minute==35)||(minute==40)||(minute==45)||(minute==50)||(minute==55)){
  if((minute%5)==0){
  q=0;//spremenljivka za pixels.show() command //zgornjim cifram za primerjavo sicer +1
  //minute_prej=minute-1;
  prekinitev=1;
  led_min = minute/5+9;
  led_h=ure-1+9;
  if(led_h>20){led_h=led_h-12;}
  if(led_min>20){led_min-=12;}
  if(led_min==9){minute_prej=20;}else{minute_prej=led_min-1;}
  w_set=0;j_set=0;k_set=0;
  //zgrunti izbiro barv kazalcev
  //color picker
      //Serial.print(" LED minute: "); //Serial.print(led_min); //Serial.print(" Minute prej: "); //Serial.println(minute_prej);
  for(int t=0;t<255;t++)//for zanka za fade in/out
    {w_set=t;j_set=t;k_set=t;
    float z=t;//Serial.print(minute_prej);//Serial.print("   time switch min  ");//Serial.println(led_min);
    ////Serial.println("Minute switch 1");
    
    main_fade();//ker znotraj for zanke velikokrat prikaze led barve
    if(f==1){main_fade();//Serial.println("main fade2");
    }//ker sicer po animaciji center fade utripne ker preskoči cikl center gradienta
    if(w_set>=w){w_set=w;}//ugotov kako da ne bo limitan na en color
    if(j_set>=j){j_set=j;}
    if(k_set>=k){k_set=k;}
    if(led_h!=minute_prej){pixels.setPixelColor(minute_prej,pixels.Color(w-w_set,j-j_set,k-k_set));//Serial.print("1");
    }
    else{pixels.setPixelColor(minute_prej,pixels.Color(255-w+(z/255.0)*(0+w_set),255-j+(z/255.0)*(0+j_set),255-k+(z/255.0)*(0+k_set)));//Serial.print("2");
    }
      //      //Serial.println("Minute switch 2");
      //  //Serial.print(led_h);//Serial.print("   ");//Serial.println(minute_prej);
    if(led_min!=led_h){
      pixels.setPixelColor(led_min,pixels.Color(w_set,j_set,k_set));//Serial.print("4");
      if(led_h!=minute_prej){pixels.setPixelColor(led_h,pixels.Color(255,255,255));//Serial.print("5");
      }
      }
    else{pixels.setPixelColor(led_min,pixels.Color(255+(z/255.0)*(0-w_set),255+(z/255.0)*(0-j_set),255+(z/255.0)*(255-k_set)));//Serial.println("6");
    }
    ////Serial.println("Minute switch 3");
    if(tsca_temp==1){main_fade();tsca_temp=0;}
    pixels.show();
    delay(10);
    pixels.clear();
    }}prekinitev=0;
}

void time_switch_ure()//za h
{ led_min = minute/5+9;
  led_h=ure-1+9;
  if(led_h>20){led_h=led_h-12;}
  if(led_min>20){led_min-=12;}
  if(led_h!=led_min){
  q=0;
  prekinitev=1;
  //ure_prej=ure-2+9;
  for(int u=0;u<=255;u++)//<= da ne bodo ledice ostale na 1/delno lit up
    {
      pixels.setPixelColor(led_h-1,pixels.Color(255-u,255-u,255-u));
      pixels.setPixelColor(led_h,pixels.Color(u,u,u));
      main_fade();
      pixels.setPixelColor(led_min,pixels.Color(w,j,k));
      //Serial.println("!!Time Switch Ure1!!");
      pixels.show();
      delay(10);
      pixels.clear();
    }}
  else{
      for(int u=0;u<=255;u++)//<= da ne bodo ledice ostale na 1/delno lit up
    {if(led_h==9){pixels.setPixelColor(20,pixels.Color(255-u,255-u,255-u));}
     else{pixels.setPixelColor(led_h-1,pixels.Color(255-u,255-u,255-u));}
      pixels.setPixelColor(led_h,pixels.Color(w-(w*u/255.0)+(255-w)*(u/255.0),j-(j*u/255.0)+(255-j)*(u/255.0),k-(k*u/255.0)+(255-k)*(u/255.0)));//trenutni spremeni barvo led_min
      main_fade();
      //pixels.setPixelColor(led_min,pixels.Color(w,j,k));
      //Serial.println("!!Time Switch Ure2!!");
      pixels.show();
      delay(10);
      pixels.clear();
    }
  }
prekinitev=0;}


void main_fade()//gradual fade za osrednjo sliko
{
  //code
  float fade_time=60*ure+minute;//Serial.print("fade time:  ");//Serial.println(fade_time);
  if((red<=fade_time)&&(fade_time<orange)){kolicnik=((fade_time-red)/(orange-red)); red_orange_gradient(kolicnik);}
  if((orange<=fade_time)&&(fade_time<yellow)){kolicnik=((fade_time-orange)/(yellow-orange)); orange_yellow_gradient(kolicnik);}
  if((yellow<=fade_time)&&(fade_time<green)){kolicnik=((fade_time-yellow)/(green-yellow)); yellow_green_gradient(kolicnik);}
  if((green<=fade_time)&&(fade_time<cyan)){kolicnik=((fade_time-green)/(cyan-green)); green_cyan_gradient(kolicnik);}
  if((cyan<=fade_time)&&(fade_time<blue)){kolicnik=((fade_time-cyan)/(blue-cyan)); cyan_blue_gradient(kolicnik);}
  if((blue<=fade_time)&&(fade_time<purple)){kolicnik=((fade_time-blue)/(purple-blue)); blue_purple_gradient(kolicnik);}
  //ura();
  /*//Serial.print(fade_time);
  //Serial.print("     ");
  //Serial.print(blue);
  //Serial.print("   ");
  //Serial.print(purple);
  //Serial.print("    ");
  //Serial.print(fade_time-blue);
  //Serial.print("    ");
  //Serial.print(purple-blue);
  //Serial.print("    ");
  //Serial.println(kolicnik);*/
  // //Serial.println("Fade Time Init");
}

void time_switch_color_picker(String color)
{
  if(color=="red"){w=255;j=0;k=0;/*//Serial.print(color);*/}
  if(color=="orange"){w=255;j=127;k=0;/*//Serial.print(color);*/}
  if(color=="yellow"){w=255;j=255;k=0;/*//Serial.print(color);*/}
  if(color=="green"){w=0;j=255;k=0;/*//Serial.print(color);*/}
  if(color=="cyan"){w=0;j=255;k=255;/*//Serial.print(color);*/}
  if(color=="blue"){w=0;j=0;k=255;/*//Serial.print(color);*/}
  if(color=="purple"){w=255;j=0;k=255;/*//Serial.print(color);*/}
}


void time_switch_color_picker_animation(String color1,String color2)
{
  time_switch_color_picker(color1);
  int w1=w;int j1=j;int k1=k;
  time_switch_color_picker(color2);
  int w2=w;int j2=j;int k2=k;
  //Serial.println("animacija za spremembo barve minutnega kazalca");
  for(int e=0;e<255;e++)
  {if((prekinitev==1||w_set<2)&&led_min!=9){pixels.setPixelColor(led_min-1,pixels.Color(w1+(e/255.0)*(w2-w1),j1+(e/255.0)*(j2-j1),k1+(e/255.0)*(k2-k1)));}
   else if((prekinitev==1||w_set<2)&&led_min==9){pixels.setPixelColor(20,pixels.Color(w1+(e/255.0)*(w2-w1),j1+(e/255.0)*(j2-j1),k1+(e/255.0)*(k2-k1)));}
   else{pixels.setPixelColor(led_min,pixels.Color(w1+(e/255.0)*(w2-w1),j1+(e/255.0)*(j2-j1),k1+(e/255.0)*(k2-k1)));}
   //Serial.print("1:  ");//Serial.print(w1+(e/255.0)*(w2-w1));//Serial.print("  2:  ");//Serial.print(j1+(e/255.0)*(j2-j1));//Serial.print("  3:  ");//Serial.println(k1+(e/255.0)*(k2-k1));
   pixels.setPixelColor(led_h,pixels.Color(255,255,255));
   main_fade();
   pixels.show();
   delay(10);
   pixels.clear();
  }
  f=1;
  tsca_temp=1;
}

// ---------------  BARVE  ------------------------
void red_orange_gradient(float gradient)//stacionaren center gradient
{
devetine = gradient*10;
 if (a==0){devetine_old=devetine;a=1;}
 if(devetine!=devetine_old){f=1;}
 else{f=0;}
 devetine_old = devetine;
     if (devetine<3){FADE_STEPS=devetine;}
    if (devetine>6){FADE_STEPS=9-devetine;}
    else{FADE_STEPS=3;}
 if(f==1){red_orange_fade(devetine);}
 else{
 for (int i=(devetine+FADE_STEPS);i<9;i++)
    {
      pixels.setPixelColor(i,pixels.Color(255,0,0));
            //Serial.print("   ");
      //Serial.print(i);
    }
     //Serial.print("  r|o  ");
    float q=1.0/3.0;//ker gre od 127 do 255
    n=1.0;
//    if (devetine<3){FADE_STEPS=devetine;}
//    if (devetine>6){FADE_STEPS=9-devetine;}
//    else{FADE_STEPS=3;}
  for (int i=devetine;i<(devetine+FADE_STEPS);i++)
    {
      pixels.setPixelColor(i, pixels.Color(255,127-127*q*n,0));//naredi fade v treh korakih
            int s=0+127*q*n;
      //Serial.print(s);
      //Serial.print("   ");
      //Serial.print(FADE_STEPS);
      //Serial.print("   .  ");
      //Serial.print(i);
      n+=1;
    }
     //Serial.print("  |  ");
 //if(devetine>3)
 // {
    for(int i=0;i<devetine;i++)
      {
        pixels.setPixelColor(i, pixels.Color(255,127,0));
                      //Serial.print("   ");
      //Serial.print(i);
      }
       //Serial.print("  |  ");
//  }
  //pixels.show();
  if((0<=devetine)&&(devetine<6)){time_switch_color_picker("red");tsca=1;}//not sure why sam ok
  else /*if((6<devetine)&&(devetine<10))*/{time_switch_color_picker("orange");tsca=2;}
  if(tsca!=tsca_prej && tsca_prej!=0){tsca_prej=tsca;time_switch_color_picker_animation("red","orange");}
  tsca_prej=tsca;

    //Serial.print("devetine:  ");
  //Serial.print(devetine);
  //Serial.print("   ");
  //Serial.print("LED za minute: ");
  //Serial.print(led_min);
  //Serial.print("   Gradient:");
  //Serial.println(gradient);
}}

//------------------------------------------------------------------
void red_orange_fade( int float_k) //animiran center gradient ; TEST FUNCTION!!!!!!!!!!!!!!!!!!!!
{//Serial.println("red_orange_fade");
//test potreben, maybe bo nenavaden zamik med kazalci fade pa main animacija fadeom
//FADE_STEPS=float_k;
//if((0<=float_k)&&(float_k<=5)){time_switch_color_picker("red");}else /*if((6<devetine)&&(devetine<10))*/{time_switch_color_picker("orange");}
if(tsca==1){time_switch_color_picker("red");}
else{time_switch_color_picker("orange");}
if(led_min==9){minute_prej=20;}else{minute_prej=led_min-1;}
for(int b=0;b<=42;b++)//42=127/3; različen gradient-->spremeni cifre, drgač same thing
{pixels.clear();    // for (int i=0;i<((float_k));i++){pixels.setPixelColor(i,pixels.Color(255,0,0));}

if(float_k>2){for (int i=0;i<((float_k-1));i++){pixels.setPixelColor(i,pixels.Color(255,127,0));}}
//else{FADE_STEPS=float_k+3;for (int i=0;i<((FADE_STEPS-3));i++){pixels.setPixelColor(i,pixels.Color(255,127,0));}}
for(int t=0;t<3;t++){
  if((float_k+1-t)<9){
pixels.setPixelColor(((float_k+1-t)),pixels.Color(255,t*127.0/3.0+(b/127.0)*127.0,0));}
//pixels.setPixelColor(((float_k-1)),pixels.Color(255,2*127.0/3.0+(b/127.0)*127.0,0)); 
//pixels.setPixelColor(((float_k-0)),pixels.Color(255,127.0/3.0+(b/127.0)*127.0,0));
//pixels.setPixelColor(((float_k+1)),pixels.Color(255,0+(b/127.0)*127.0,0));
}
      /*if(devetine>3)*/for(int i=((float_k+2));i<9;i++){pixels.setPixelColor(i, pixels.Color(255,0,0));}
 // if((1<float_k)&&(float_k<6)){time_switch_color_picker("blue");}else /*if((6<devetine)&&(devetine<10))*/{time_switch_color_picker("purple");}
if(prekinitev==1){  if(((minute_prej)!=led_h)&&((minute_prej)>7)){pixels.setPixelColor(minute_prej, pixels.Color(w,j,k));pixels.setPixelColor(led_h, pixels.Color(255,255,255));}
      else{pixels.setPixelColor(minute_prej, pixels.Color(255-w,255-j,255-k));}}
      else{if(led_min!=led_h){pixels.setPixelColor(led_min, pixels.Color(w,j,k));pixels.setPixelColor(led_h, pixels.Color(255,255,255));}
      else{pixels.setPixelColor(led_min, pixels.Color(255-w,255-j,255-k));}}

//delay(20);
pixels.show();      
delay(50);
//pixels.clear();
}pixels.clear();prekinitev=0;}
//----------------------------------------------------------------
void orange_yellow_gradient(float gradient)//stacionaren center gradient
{//Serial.println("  o|y  ");
devetine = gradient*10;
  if (a==0){devetine_old=devetine;a=1;}
 if(devetine!=devetine_old){f=1;}
 else{f=0;}
     if (devetine<3){FADE_STEPS=devetine;}
    if (devetine>6){FADE_STEPS=9-devetine;}
    else{FADE_STEPS=3;}
 devetine_old = devetine;
 if(f==1){orange_yellow_fade(devetine);}
 else{
 for (int i=(devetine+FADE_STEPS);i<9;i++)
    {
      pixels.setPixelColor(i,pixels.Color(255,127,0));
            //Serial.print("   ");
      //Serial.print(i);
    }
     //Serial.print("  o|y  ");
    float q=1.0/3.0;//ker gre od 127 do 255
    n=1.0;
  //  if (devetine<3){FADE_STEPS=devetine;}
  //  if (devetine>6){FADE_STEPS=9-devetine;}
  //  else{FADE_STEPS=3;}
 for (int i=devetine;i<(devetine+FADE_STEPS);i++)
    {
      pixels.setPixelColor(i, pixels.Color(255,255-127*q*n,0));//naredi fade v treh korakih
            int s=127+127*q*n;
      //Serial.print(s);
      //Serial.print("   ");
      //Serial.print(FADE_STEPS);
      //Serial.print("   .  ");
      //Serial.print(i);
      n+=1;
    }
     //Serial.print("  |  ");
// if(devetine>3)
//  {
    for(int i=0;i<devetine;i++)
      {
        pixels.setPixelColor(i, pixels.Color(255,255,0));
                      //Serial.print("   ");
      //Serial.print(i);
      }
       //Serial.print("  |  ");
//  }
  //pixels.show();
  if((0<=devetine)&&(devetine<6)){time_switch_color_picker("orange");}//not sure why sam ok
  else /*if((6<devetine)&&(devetine<10))*/{time_switch_color_picker("yellow");}

    //Serial.print("devetine:  ");
  //Serial.print(devetine);
  //Serial.print("   ");
  //Serial.print("LED za minute: ");
  //Serial.print(led_min);
  //Serial.print("   Gradient:");
  //Serial.println(gradient);
}}

//------------------------------------------------------------------
void orange_yellow_fade( int float_k) //animiran center gradient ; TEST FUNCTION!!!!!!!!!!!!!!!!!!!!
{
//test potreben, maybe bo nenavaden zamik med kazalci fade pa main animacija fadeom
//FADE_STEPS=float_k;
  if((0<=float_k)&&(float_k<=5)){time_switch_color_picker("orange");}else /*if((6<devetine)&&(devetine<10))*/{time_switch_color_picker("yellow");}
if(led_min==9){minute_prej=20;}else{minute_prej=led_min-1;}
for(int b=0;b<=42;b++)//42=127/3; različen gradient-->spremeni cifre, drgač same thing
{pixels.clear();    // for (int i=0;i<((float_k));i++){pixels.setPixelColor(i,pixels.Color(255,0,0));}

if(float_k>2){for (int i=0;i<((float_k-1));i++){pixels.setPixelColor(i,pixels.Color(255,255,0));}}
//else{FADE_STEPS=float_k+3;for (int i=0;i<((FADE_STEPS-3));i++){pixels.setPixelColor(i,pixels.Color(255,127,0));}}
for(int t=0;t<3;t++){
  if((float_k+1-t)<9){
    pixels.setPixelColor(((float_k+1-t)),pixels.Color(255,127+t*127.0/3.0+(b/127.0)*127.0,0));}
//pixels.setPixelColor(((float_k-1)),pixels.Color(255,127+2*127.0/3.0+(b/127.0)*127.0,0)); 
//pixels.setPixelColor(((float_k-0)),pixels.Color(255,127+127.0/3.0+(b/127.0)*127.0,0));
//pixels.setPixelColor(((float_k+1)),pixels.Color(255,127+(b/127.0)*127.0,0));
}
      /*if(devetine>3)*/for(int i=((float_k+2));i<9;i++){pixels.setPixelColor(i, pixels.Color(255,127,0));}
 // if((1<float_k)&&(float_k<6)){time_switch_color_picker("blue");}else /*if((6<devetine)&&(devetine<10))*/{time_switch_color_picker("purple");}
if(prekinitev==1){  if(((minute_prej)!=led_h)&&((minute_prej)>7)){pixels.setPixelColor(minute_prej, pixels.Color(w,j,k));pixels.setPixelColor(led_h, pixels.Color(255,255,255));}
      else{pixels.setPixelColor(minute_prej, pixels.Color(255-w,255-j,255-k));}}
      else{if(led_min!=led_h){pixels.setPixelColor(led_min, pixels.Color(w,j,k));pixels.setPixelColor(led_h, pixels.Color(255,255,255));}
      else{pixels.setPixelColor(led_min, pixels.Color(255-w,255-j,255-k));}}
//delay(20);
pixels.show();      
delay(50);
//pixels.clear();
}pixels.clear();prekinitev=0;}
//-------------------------------------------------------------------

void yellow_green_gradient(float gradient)
{
devetine = gradient*10;
//Serial.print(a);//Serial.print("  ");//Serial.print(devetine);//Serial.print("  ");//Serial.println(devetine_old);
////Serial.print(a);//Serial.print("  ");//Serial.print(devetine);//Serial.print("  ");//Serial.println(devetine_old);
 if (a==0){devetine_old=devetine;a=1;}
 if(devetine!=devetine_old){f=1;}
 else{f=0;}
 devetine_old = devetine;
 if(f==1){yellow_green_fade(devetine);}
 else{
 for (int i=(devetine+FADE_STEPS);i<9;i++)
    {
      pixels.setPixelColor(i,pixels.Color(255,255,0));
            //Serial.print("center:");
      //Serial.println(i);
    }
    // //Serial.print("  y|g  ");
    float q=1.0/3.0;
    n=1.0;
    if (devetine<3){FADE_STEPS=devetine;}
    if (devetine>6){FADE_STEPS=9-devetine;}
    else{FADE_STEPS=3;}
 for (int i=devetine;i<(devetine+FADE_STEPS);i++)
    {
      pixels.setPixelColor(i, pixels.Color(0+255*q*n,255,0));
            int s=255-127*q*n;
            //Serial.print("center:");
      //Serial.println(i);
      n+=1;
    }
    // //Serial.print("  |  ");
// if(devetine>3)
//  {
    for(int i=0;i<devetine;i++)
      {
        pixels.setPixelColor(i, pixels.Color(0,255,0));
            //Serial.print("center:");
      //Serial.println(i);
      }
     //  //Serial.print("  |  ");
//  }
  //pixels.show();
  if((0<=devetine)&&(devetine<6)){time_switch_color_picker("yellow");}
  else /*if((6<devetine)&&(devetine<10))*/{time_switch_color_picker("green");}

  //Serial.print("devetine:  ");
  //Serial.print(devetine);
  //Serial.print("   ");
  //Serial.print("LED za minute: ");
  //Serial.print(led_min);
  //Serial.print("   Gradient:");
  //Serial.println(gradient);
}}

//------------------------------------------------------------------
void yellow_green_fade( int float_k) //animiran center gradient ; TEST FUNCTION!!!!!!!!!!!!!!!!!!!!
{
//test potreben, maybe bo nenavaden zamik med kazalci fade pa main animacija fadeom
//FADE_STEPS=float_k;
  if((0<=float_k)&&(float_k<=5)){time_switch_color_picker("yellow");}else /*if((6<devetine)&&(devetine<10))*/{time_switch_color_picker("green");}
if(led_min==9){minute_prej=20;}else{minute_prej=led_min-1;}
for(int b=0;b<=42;b++)//42=127/3; različen gradient-->spremeni cifre, drgač same thing
{pixels.clear();    // for (int i=0;i<((float_k));i++){pixels.setPixelColor(i,pixels.Color(255,0,0));}

if(float_k>2){for (int i=0;i<((float_k-1));i++){pixels.setPixelColor(i,pixels.Color(0,255,0));}}
//else{FADE_STEPS=float_k+3;for (int i=0;i<((FADE_STEPS-3));i++){pixels.setPixelColor(i,pixels.Color(255,127,0));}}
for(int t=0;t<3;t++){
  if((float_k+1-t)<9){pixels.setPixelColor(((float_k+1-t)),pixels.Color(255-t*255.0/3.0-(b/127.0)*255.0,255,0)); }
//pixels.setPixelColor(((float_k-1)),pixels.Color(255-2*255.0/3.0-(b/127.0)*255.0,255,0)); 
//pixels.setPixelColor(((float_k-0)),pixels.Color(255-1*255.0/3.0-(b/127.0)*255.0,255,0));
//pixels.setPixelColor(((float_k+1)),pixels.Color(255-0*255.0/3.0-(b/127.0)*255.0,255,0));
}
      /*if(devetine>3)*/for(int i=((float_k+2));i<9;i++){pixels.setPixelColor(i, pixels.Color(255,255,0));}
 // if((1<float_k)&&(float_k<6)){time_switch_color_picker("blue");}else /*if((6<devetine)&&(devetine<10))*/{time_switch_color_picker("purple");}
if(prekinitev==1){if(((minute_prej)!=led_h)&&((minute_prej)>7)){pixels.setPixelColor(minute_prej, pixels.Color(w,j,k));pixels.setPixelColor(led_h, pixels.Color(255,255,255));}
      else{pixels.setPixelColor(minute_prej, pixels.Color(255-w,255-j,255-k));}}
      else{if(led_min!=led_h){pixels.setPixelColor(led_min, pixels.Color(w,j,k));pixels.setPixelColor(led_h, pixels.Color(255,255,255));}
      else{pixels.setPixelColor(led_min, pixels.Color(255-w,255-j,255-k));}}
//delay(20);
pixels.show();  //Serial.print("  y|g fade ");    
delay(50);
//pixels.clear();
}pixels.clear();prekinitev=0;}
//-------------------------------------------------------------------

void green_cyan_gradient(float gradient)
{//Serial.println("  g|c fade ");
 devetine = gradient*10;
 if (a==0){devetine_old=devetine;a=1;}
 if(devetine!=devetine_old){f=1;}
 else{f=0;}
 devetine_old = devetine;
 if(f==1){green_cyan_fade(devetine);}
 else{
 for (int i=(devetine+FADE_STEPS);i<9;i++)
    {
      pixels.setPixelColor(i, pixels.Color(255,255,0));
      int a=127; int b=255; int c=0;
//Serial.print("LED: ");//Serial.print(i);
      //Serial.print("  Barva: ");//Serial.print(a); //Serial.print(" , ");//Serial.print(b); //Serial.print(" , ");//Serial.println(c);
    }
     //Serial.println("    g|c   ");
    float q=1.0/3.0;
    n=1.0;
    if (devetine<3){FADE_STEPS=devetine;}
    if (devetine>6){FADE_STEPS=9-devetine;}
    else{FADE_STEPS=3;}
  for (int i=devetine;i<(devetine+FADE_STEPS);i++)
    {
      pixels.setPixelColor(i, pixels.Color(0+255*q*n,255,255-255*q*n));
           /* int s=127-127*q*n;
      //Serial.print(s);
      //Serial.print("   ");
      //Serial.print(FADE_STEPS);
      //Serial.print("   .  ");
      //Serial.print(i);*/
      int a=127-127*q*n; int b=255; int c=0+255*q*n;
      //Serial.print("LED: ");//Serial.print(i);
      //Serial.print("  Barva: ");//Serial.print(a); //Serial.print(" , ");//Serial.print(b); //Serial.print(" , ");//Serial.println(c);
      n=n+1.0;
    }
     //Serial.println("Nov for loop");
 //if(devetine>3)
 // {
    for(int i=0;i<devetine;i++)
      {
        pixels.setPixelColor(i, pixels.Color(0,255,255));
       //Serial.print("LED: ");//Serial.print(i);
      //Serial.print("  Barva: ");//Serial.print("0"); //Serial.print(" , ");//Serial.print("255"); //Serial.print(" , ");//Serial.println("255");
      }
       //Serial.println("Nov for loop");
 // }
 // pixels.show();
if((0<=devetine)&&(devetine<6)){time_switch_color_picker("green");}
  else/* if((6<devetine)&&(devetine<10))*/{time_switch_color_picker("cyan");}

  //Serial.print("devetine:  ");
  //Serial.print(devetine);
  //Serial.print("   ");
  //Serial.print("LED za minute: ");
  //Serial.print(led_min);
  //Serial.print("   Gradient:");
  //Serial.println(gradient);
}}

//------------------------------------------------------------------
void green_cyan_fade( int float_k) //animiran center gradient ; TEST FUNCTION!!!!!!!!!!!!!!!!!!!!
{
//test potreben, maybe bo nenavaden zamik med kazalci fade pa main animacija fadeom
//FADE_STEPS=float_k;
  if((0<=float_k)&&(float_k<=5)){time_switch_color_picker("green");}else /*if((6<devetine)&&(devetine<10))*/{time_switch_color_picker("cyan");}
if(led_min==9){minute_prej=20;}else{minute_prej=led_min-1;}
for(int b=0;b<=42;b++)//42=127/3; različen gradient-->spremeni cifre, drgač same thing
{pixels.clear();    // for (int i=0;i<((float_k));i++){pixels.setPixelColor(i,pixels.Color(255,0,0));}

if(float_k>2){for (int i=0;i<((float_k-1));i++){pixels.setPixelColor(i,pixels.Color(0,255,255));}}
//else{FADE_STEPS=float_k+3;for (int i=0;i<((FADE_STEPS-3));i++){pixels.setPixelColor(i,pixels.Color(255,127,0));}}
for(int t=0;t<3;t++){
  if((float_k+1-t)<9){pixels.setPixelColor(((float_k+1-t)),pixels.Color(255-t*255.0/3.0-(b/127.0)*255.0,255,0+t*255.0/3.0+(b/127.0)*255.0));}
//pixels.setPixelColor(((float_k-1)),pixels.Color(255-2*255.0/3.0-(b/127.0)*255.0,255,0+2*255.0/3.0+(b/127.0)*255.0)); 
//pixels.setPixelColor(((float_k-0)),pixels.Color(255-1*255.0/3.0-(b/127.0)*255.0,255,0+1*255.0/3.0+(b/127.0)*255.0));
//pixels.setPixelColor(((float_k+1)),pixels.Color(255-(b/127.0)*255.0,255,0+(b/127.0)*255.0));
}
      /*if(devetine>3)*/for(int i=((float_k+2));i<9;i++){pixels.setPixelColor(i, pixels.Color(255,255,0));}
 // if((1<float_k)&&(float_k<6)){time_switch_color_picker("blue");}else /*if((6<devetine)&&(devetine<10))*/{time_switch_color_picker("purple");}
if(prekinitev==1){  if(((minute_prej)!=led_h)&&((minute_prej)>7)){pixels.setPixelColor(minute_prej, pixels.Color(w,j,k));pixels.setPixelColor(led_h, pixels.Color(255,255,255));}
      else{pixels.setPixelColor(minute_prej, pixels.Color(255-w,255-j,255-k));}}
      else{if(led_min!=led_h){pixels.setPixelColor(led_min, pixels.Color(w,j,k));pixels.setPixelColor(led_h, pixels.Color(255,255,255));}
      else{pixels.setPixelColor(led_min, pixels.Color(255-w,255-j,255-k));}}
//delay(20);
pixels.show();      
delay(50);
//pixels.clear();
}pixels.clear();prekinitev=0;}
//-------------------------------------------------------------------

void cyan_blue_gradient(float gradient)
{
 devetine = gradient*10;
 if (a==0){devetine_old=devetine;a=1;}
 if(devetine!=devetine_old){f=1;}
 else{f=0;}
 devetine_old = devetine;
 if(f==1){cyan_blue_fade(devetine);}
 else{
 for (int i=(devetine+FADE_STEPS);i<9;i++)
    {
      pixels.setPixelColor(i,pixels.Color(0,255,255));
         //Serial.print("   ");
      //Serial.print(i);
    }
    //Serial.print("  c|b  ");
    float q=1.0/3.0;
    n=1.0;
    if (devetine<3){FADE_STEPS=devetine;}
    if (devetine>6){FADE_STEPS=9-devetine;}
    else{FADE_STEPS=3;}
  for (int i=devetine;i<(devetine+FADE_STEPS);i++)
    {
      pixels.setPixelColor(i, pixels.Color(0,0+255*q*n,255));
            int s=255-255*q*n;
      //Serial.print(s);
      //Serial.print("   ");
      //Serial.print(FADE_STEPS);
      //Serial.print("   .  ");
      //Serial.print(i);
      n+=1;
    }
     //Serial.print("  |  ");
 //if(devetine>3)
 // {
    for(int i=0;i<devetine;i++)
      {
        pixels.setPixelColor(i, pixels.Color(0,0,255));
                      //Serial.print("   ");
      //Serial.print(i);
      }
       //Serial.print("  |  ");
 // }
 // pixels.show();
 if((0<=devetine)&&(devetine<6)){time_switch_color_picker("cyan");}
  else /*if((6<devetine)&&(devetine<10))*/{time_switch_color_picker("blue");}

  //Serial.print("devetine:  ");
  //Serial.print(devetine);
  //Serial.print("   ");
  //Serial.print("LED za minute: ");
  //Serial.print(led_min);
  //Serial.print("   Gradient:");
  //Serial.println(gradient);
}}

//------------------------------------------------------------------
void cyan_blue_fade( int float_k) //animiran center gradient ; TEST FUNCTION!!!!!!!!!!!!!!!!!!!!
{
//test potreben, maybe bo nenavaden zamik med kazalci fade pa main animacija fadeom
//FADE_STEPS=float_k;
  if((0<=float_k)&&(float_k<=5)){time_switch_color_picker("cyan");}else /*if((6<devetine)&&(devetine<10))*/{time_switch_color_picker("blue");}
if(led_min==9){minute_prej=20;}else{minute_prej=led_min-1;}
for(int b=0;b<=42;b++)//42=127/3; različen gradient-->spremeni cifre, drgač same thing
{pixels.clear();    // for (int i=0;i<((float_k));i++){pixels.setPixelColor(i,pixels.Color(255,0,0));}

if(float_k>2){for (int i=0;i<((float_k-1));i++){pixels.setPixelColor(i,pixels.Color(0,0,255));}}
//else{FADE_STEPS=float_k+3;for (int i=0;i<((FADE_STEPS-3));i++){pixels.setPixelColor(i,pixels.Color(255,127,0));}}
for(int t=0;t<3;t++){
  if((float_k+1-t)<9){pixels.setPixelColor(((float_k+1-t)),pixels.Color(0,255-t*255.0/3.0-(b/127.0)*255.0,255)); }
//pixels.setPixelColor(((float_k-1)),pixels.Color(0,255-2*255.0/3.0-(b/127.0)*255.0,255)); 
//pixels.setPixelColor(((float_k-0)),pixels.Color(0,255-1*255.0/3.0-(b/127.0)*255.0,255));
//pixels.setPixelColor(((float_k+1)),pixels.Color(0,255-(b/127.0)*255.0,255));
}
      /*if(devetine>3)*/for(int i=((float_k+2));i<9;i++){pixels.setPixelColor(i, pixels.Color(0,255,255));}
 // if((1<float_k)&&(float_k<6)){time_switch_color_picker("blue");}else /*if((6<devetine)&&(devetine<10))*/{time_switch_color_picker("purple");}
if(prekinitev==1){  if(((minute_prej)!=led_h)&&((minute_prej)>7)){pixels.setPixelColor(minute_prej, pixels.Color(w,j,k));pixels.setPixelColor(led_h, pixels.Color(255,255,255));}
      else{pixels.setPixelColor(minute_prej, pixels.Color(255-w,255-j,255-k));}}
      else{if(led_min!=led_h){pixels.setPixelColor(led_min, pixels.Color(w,j,k));pixels.setPixelColor(led_h, pixels.Color(255,255,255));}
      else{pixels.setPixelColor(led_min, pixels.Color(255-w,255-j,255-k));}}
//delay(20);
pixels.show();      
delay(50);
//pixels.clear();
}pixels.clear();prekinitev=0;}
//-------------------------------------------------------------------

void blue_purple_gradient(float gradient)
{
 devetine = gradient*10;
 if (a==0){devetine_old=devetine;a=1;}
 if(devetine!=devetine_old){f=1;}
 else{f=0;}
 devetine_old = devetine;
 if(f==1){blue_purple_fade(devetine);}
 else{
for (int i=(devetine+FADE_STEPS);i<9;i++)
    {
      pixels.setPixelColor(i,pixels.Color(0,0,255));
      //Serial.print("   ");
      //Serial.print(i);
    }
    //Serial.print("  b|p  ");
    float q=1.0/3.0;
    n=1.0;
    if (devetine<3){FADE_STEPS=devetine;}
    if (devetine>6){FADE_STEPS=9-devetine;}
    else{FADE_STEPS=3;}
  for (int i=devetine;i<(devetine+FADE_STEPS);i++)
    {
      pixels.setPixelColor(i,pixels.Color(255-255*q*n,0,255));
      int s=0+255*q*n;
      //Serial.print(s);
      //Serial.print("   ");
      //Serial.print(FADE_STEPS);
      //Serial.print("   .  ");
      //Serial.print(i);
      n+=1;

    }
 
    //Serial.print("  |  ");
 //if(devetine>3)
 // {
    for(int i=0;i<devetine;i++)
      {
        pixels.setPixelColor(i,pixels.Color(255,0,255));
              //Serial.print("   ");
      //Serial.print(i);
      }
      //Serial.println(" ");
 // }
  //pixels.show();
  if((0<=devetine)&&(devetine<6)){time_switch_color_picker("blue");}
  else /*((6<devetine)&&(devetine<10))*/{time_switch_color_picker("purple");}//pazi 6< in <6

  //Serial.print("devetine:  ");
  //Serial.print(devetine);
  //Serial.print("   ");
  //Serial.print("LED za minute: ");
  //Serial.print(led_min);
  //Serial.print("   Gradient:");
  //Serial.println(gradient);
}}

//------------------------------------------------------------------
void blue_purple_fade(int float_k) //animiran center gradient ; TEST FUNCTION!!!!!!!!!!!!!!!!!!!!
{
//test potreben, maybe bo nenavaden zamik med kazalci fade pa main animacija fadeom
//FADE_STEPS=float_k;
//if(prekinitev==1){led_min-=1;}
  if((0<=float_k)&&(float_k<=5)){time_switch_color_picker("blue");}else /*if((6<devetine)&&(devetine<10))*/{time_switch_color_picker("purple");}
if(led_min==9){minute_prej=20;}else{minute_prej=led_min-1;}
for(int b=0;b<=42;b++)//42=127/3; različen gradient-->spremeni cifre, drgač same thing
{pixels.clear();    // for (int i=0;i<((float_k));i++){pixels.setPixelColor(i,pixels.Color(255,0,0));}

if(float_k>2){for (int i=0;i<((float_k-1));i++){pixels.setPixelColor(i,pixels.Color(255,0,255));}}
//else{FADE_STEPS=float_k+3;for (int i=0;i<((FADE_STEPS-3));i++){pixels.setPixelColor(i,pixels.Color(255,127,0));}}
float g=b;
for(int t=0;t<3;t++){
  if((float_k+1-t)<9){pixels.setPixelColor(((float_k+1-t)),pixels.Color(0+t*255.0/3.0+(g/127.0)*255.0,0,255)); }
//pixels.setPixelColor(((float_k-1)),pixels.Color(0+2*255.0/3.0+(g/127.0)*255.0,0,255)); 
//pixels.setPixelColor(((float_k+0)),pixels.Color(0+1*255.0/3.0+(g/127.0)*255.0,0,255));
//pixels.setPixelColor(((float_k+1)),pixels.Color(0+0*255.0/3.0+(g/127.0)*255.0,0,255));
}
      /*if(devetine>3)*/for(int i=((float_k+2));i<9;i++){pixels.setPixelColor(i, pixels.Color(0,0,255));}
 // if((1<float_k)&&(float_k<6)){time_switch_color_picker("blue");}else /*if((6<devetine)&&(devetine<10))*/{time_switch_color_picker("purple");}
if(prekinitev==1){  if(((minute_prej)!=led_h)&&((minute_prej)>7)){pixels.setPixelColor(minute_prej, pixels.Color(w,j,k));pixels.setPixelColor(led_h, pixels.Color(255,255,255));}
      else{pixels.setPixelColor(minute_prej, pixels.Color(255-w,255-j,255-k));}}
      else{if(led_min!=led_h){pixels.setPixelColor(led_min, pixels.Color(w,j,k));pixels.setPixelColor(led_h, pixels.Color(255,255,255));}
      else{pixels.setPixelColor(led_min, pixels.Color(255-w,255-j,255-k));}}
//delay(20);
pixels.show();  //Serial.print("  fade  "); //Serial.print(led_min);//Serial.print("  ");//Serial.print(led_h);   
delay(50);
//pixels.clear();
}pixels.clear();prekinitev=0;}
//-------------------------------------------------------------------









/*  while(connection==0){
    for(int p=0;p<255;p++){
    for(int o=0;0<21;o++)
      pixels.setPixelColor(o,(p,p,p));
  }
  for(int p=255;p>0;p--){
    for(int o=0;0<21;o++)
      pixels.setPixelColor(o,(p,p,p));
  }
  wifi_temporary();}
}*/
/*for(int a=0;a<10;a++){
red_orange_fade(a);
delay(3000);}*/



//wifi setup stuff:
//void wifi_connection()
//{
  
//}



/*  
void sleep() //funkcija ni v uporabi, ker ni hardware prilagojen za deepsleep
{
 EEPROM.write(0,spanec++);//ker je deepsleep omejen šteje kolikokrat zaspi in se zbudi
 ESP.deepSleep(60000000);//deepsleep za 1h (max71min)
}
*/

/*
void wifi_temporary()
{
  //refresha cajt
//Serial.println("Reading EEPROM ssid");

  String esid;
  for (int i = 0; i < 32; ++i)
  {
    esid += char(EEPROM.read(i));
  }
  //Serial.println();
  //Serial.print("SSID: ");
  //Serial.println(esid);
  //Serial.println("Reading EEPROM pass");

  String epass = "";
  for (int i = 32; i < 96; ++i)
  {
    epass += char(EEPROM.read(i));
  }
  //Serial.print("PASS: ");
  //Serial.println(epass);


  WiFi.begin(esid.c_str(), epass.c_str());
  if (testWifi())
  {
    //Serial.println("Succesfully Connected!!!");
    connection=1;
    return;
  }
  else
  {
    //Serial.println("Turning the HotSpot On");
    launchWeb();
    setupAP();// Setup HotSpot
  }

  //Serial.println();
  //Serial.println("Waiting.");

  while ((WiFi.status() != WL_CONNECTED))
  {
    //Serial.print(".");
    delay(100);
    server.handleClient();
  }
timeClient.begin();

timeClient.update();
delay(10);
ure = timeClient.getHours();
minute = timeClient.getMinutes();
sekunde = timeClient.getSeconds();
delay(10);
WiFi.disconnect();
}*/
