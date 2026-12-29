# Muudatused

## v0.7 – 2026-12-29
- Kõigi vaadete näidud on telefonist valitavad: uus vahekaart *Näidikud* (vaade → koht → näit 76 näidu hulgast).
  Muudatus on kohe ekraanil, jääb pärast süüte väljalülitamist meelde ja iga vaate saab eraldi vaikenäitudele taastada.
- Ribade ja kellade skaalad (TULBAD, RACE 2, ANALOOG väikesed kellad) kohanduvad valitud näiduga;
  TULBAD ja ANDMED alustavad muudetud koha min/max arvestust uuesti.
- Ühikud (°C/°F, bar/psi) kehtivad nüüd kohe, taaskäivitust pole vaja.
- *Vaikeseaded* taastab ka vaadete näidud.

## v0.6.4 – 2026-12-29
- **TÄNAV:** kellad on suuremad (läbimõõt 372 → 432 px, numbrid samuti) ja ulatuvad peaaegu ekraani servadeni; keskmine
  tulp on kitsam ja ribad kõrgemad. Spidomeetril on 50 km/h kriips punane.
- **Tänavarežiim ka vaadetes RACE, RACE 2 ja KIIRUS:** suunatuled, kaugtuled ja läbisõit. RACE 2 ja KIIRUS vaates on
  kaugtuled üleval vasakul kella ees.

## v0.6.3 – 2026-12-26
- **TULBAD uuel kujul:** kuus näidikukaarti suure väärtuse, skaalaga tulba ja sõidu min/max-iga.
  - Punane ala tulbal = hoiatuse piir SEADETEST; õlirõhul liigub piir pööretega (õlirõhu kõver).
  - Ülerõhu tulp algab nullist (vaakum alla, rõhk üles), AFR tulp 14,7-st (rikas alla, lahja üles). Külm vesi
    (< 60 °C) on sinine, hoiatuse korral läheb kogu kaart punaseks.
  - Nooled tulba kõrval ja MIN / MAX kaardi all: loetakse töötava mootoriga, alates 5 s pärast käivitust;
    nullimine ANDMED → NULLI TIPUD.
  - Pöörete riba skaala ning kollase ja punase alaga; käigu kõrval IAT, kütuse rõhk, EGT ja pihustite töötsükkel;
    all kell, olekulipud ja GPS. Tänavarežiimis suunatuled, kaugtuli ja läbisõit.
- **KOKPIT:** tahhomeetri punase ala kohalt on eraldi punane joon eemaldatud (riba ise on seal punane); spidomeetri
  „300“ otsast kadus ekslik punane täpp.

## v0.6.2 – 2026-12-16
- **KOKPIT:** kogu vaade on madalam ja ekraani keskel (kuju ei ulatu enam ülemise ja alumise servani), külgnurgad
  täpselt keskkõrgusel. Kiirus on samal kõrgusel kui pöörded, käigu näidik on väiksem.

## v0.6.1 – 2026-12-16
- **Uus vaade KOKPIT:** kogu ekraani laiune ümarate nurkadega kandiline kontuur – vasak pool tahhomeeter
  (0 all → 9000 üleval, punane ala pöördepiirist), parem pool spidomeeter (0–300 km/h), mõlemad alt üles täituvad;
  kaarte sees pöörded ning käik ja kiirus, keskel 2 × 5 näidikut ribaga (hoiatuse korral punane). Ülemises süvendis
  tänavarežiimis suunatuled ja kaugtuli, rajarežiimis olekulipud; alumises (kitsamas) süvendis läbisõit.
  BMW digidashi stiilis: lai pidev riba (täide tumedast heledaks, punases alas tumepunane), õhuke
  väliskontuur (süvendite nurgad teravad), valge osuti, punase ala kriipsud ja numbrid punased, suured pöörded ja kiirus, käik raamis kiiruse all, pöörete
  kohal 6 shift-tuld, näidikud kaartidel, õrn taustaüleminek.
- **Uus vaade TULBAD:** kuus püsttulpa (ülerõhk, õlirõhk, õli temp, vesi, AFR, aku), väärtus tulba kohal; hoiatuse
  korral läheb tulp koos väärtusega punaseks. Üleval pöörete riba (kollane shift-alast, punane pöördepiiril,
  vahetamise hetkel vilgub sinisena), pöörded, käik ja kiirus. Vaate saab SEADETES peita nagu teisi.
- **KIIRUS:** pöörete kaare segmentidel on õrnalt ümarad nurgad (4,5 px).
- **0–100 vaade on nüüd KIIRENDUS:**
  - vasakul drag-foorituled: peatu ≥ 1 s → stage-tuled, kolm kollast 0,5 s kaupa, siis roheline. Aeg jookseb
    rohelisest (sisaldab reaktsiooniaega, nagu kiirendusrajal); tulemuse juures on reaktsiooniaeg. Liikumine enne
    rohelist = punane tuli ja VALESTART.
  - kiiruse riba asemel pöörete riba (sinine, kollane alates „Kollane / esimene tuli“, punane üle pöördepiiri,
    vilgub „Vaheta käiku“ pööretel); paremal kiirus ja pöörded numbrina.
  - nupp VAHETA: **0–100 km/h** või **400 m** režiim (jääb meelde). 400 m: vaheaeg 0–100, tulemuse juures
    lõpukiirus; distants GPS-kiirusest, sõidu ajal riba ja meetrid suure aja kohal. Kummalgi režiimil oma parim
    ja viimased, NULLI nullib praeguse režiimi.
  - VIIMASED kastis 8 viimast tulemust kahes veerus (varem 5, viies ei mahtunud ära).
  - NB: aeg on nüüd reaktsiooniaja võrra pikem kui varem (varem jooksis aeg liikumise algusest).
- **Uus vaade ÖÖ** (ANALOOG järel): öiseks tänavasõiduks ainult kiirus ja käik tumepunasena, üleval 5 shift-tuld
  (süttivad „Kollane / esimene tuli“ pööretest, vilguvad „Vaheta käiku“ pööretel), all vesi, õlirõhk ja aku.
  Kell ja GPS on peidus; hoiatuse korral läheb vastav väärtus heledaks ja tuleb tavaline hoiatusriba.
  Tänavarežiimis lisaks kaugtuli, suunatuled ja CHECK ENGINE – kõik sama punasega.

## v0.6 – 2026-12-15
- **Delta-riba ja ennustatud ringiaeg** (RING ja RADA vaade): riba keskel on 0, roheline kasvab vasakule (parimast
  ringist ees), punane paremale (maas), täis riba = 2 s. Ennustus = parim ring + praegune vahe. Riba on peidus, kuni
  vahet pole teada (esimene ring, rajalt kaugel).
- **SEADED** pole enam vaadete järjekorras: see avaneb ekraani ülaservast alla libistades, tagasi eelmisse vaatesse
  libistusega vasakule/paremale või alt üles.
- **ANALOOG:** spidomeetril on 50 km/h juures pikem punane kriips; osutid (eriti õlirõhk) liiguvad sujuvalt
  0,1° kaupa, mitte 1 bar hüpetega.
- **ANALOOG:** spidomeetri ja tahhomeetri osutid on ~40 % paksemad.
- **ANALOOG:** CHECK ENGINE tuli on nähtav ainult tänavarežiimis (nagu läbisõit).
- **Logi graafik telefonis:** veebilehe Logid all on iga faili juures „Graafik“. Näitab valitud kanaleid ajas
  (vaikimisi pöörded, kiirus, ülerõhk, AFR), puudutusega näeb väärtusi, „+“/„−“ suurendab. Piigid ei kao ka
  pika sõidu korral (igas punktis min ja max).
- **KIIRUS:** pöörete kaare segmentide jooned on peenemad (3 → 2 px) ja ulatuvad kaare servast servani.

## v0.5.4 – 2026-12-15
- KIIRUS vaade: kaar, külgede näidikud ja käik on ekraani keskel (varem allservas, üleval jäi tühi ruum).
  Pöörete kaar on jaotatud segmentideks (joon iga 250 rpm järel) ja kaare taust näitab tsoone tumedalt: sinine,
  kollane ja punane vastavalt seadetele (vt allpool).
- **Pöörete värvid seadetest:** SEADED → PÖÖRDED JA SHIFT-LIGHT: **Kollane / esimene tuli** (vaikimisi 5750, varem
  6200) ja uus **Punane / pöördepiir**: vaikimisi 0 = võetakse ECU-lt (nagu varem; kui ECU ei saada, 7250), muu
  väärtus kirjutab ECU oma üle. Kõigis vaadetes (RACE, RACE 2, TÄNAV, ANALOOG, KIIRUS) lähevad pöörded nende järgi
  kollaseks ja punaseks. Seadete samm on 50 rpm.
- **Vaheta käiku (vilgub)** vaikimisi 6750 (varem 7500). Pöördepiiril on pöörded püsivalt punased ka siis, kui
  vilkumine on juba alanud (TÄNAV, KIIRUS, RACE 2).
- **RACE 2:** pöörete riba on kõrgem (segmendid 42 → 64 px) ja kaarduv tõus ulatub 3000 pöördeni (varem ~2400);
  tõusul kasvab ka segmentide kõrgus (36 → 64 px), alates 3000-st on kõrgus ühtlane.
  Käigu numbri taga olev kuma on sujuv (eelnevalt joonistatud pilt ditheringuga), varem paistis 16-bitisel ekraanil astmeline.
- **Demo:** pöörded jõuavad pöördepiirini (7250) ja käik vahetub seal, nii et demos on näha kõik värvid.

## v0.5.3 – 2026-12-15
- **ANALOOG vaade uus:** spidomeeter ja tahhomeeter on palju suuremad (üle ekraani laiuse), vesi ja õlirõhk
  alumistes nurkades osaliselt suurte peal, kütusekulu kella pole. All keskel **CHECK ENGINE** tuli (põleb, kui ECU-l
  on veakood). Tänavarežiimis tuled üleval ja läbisõit all kahe kella vahel.

## v0.5.2 – 2026-12-02
- **Parandus päris plaadil:** v0.5.1 ja vanemad taaskäivitusid plaadil ~3 s järel (ekraan vilkus valge / sinine /
  must). Dashi graafika võttis sisemisest mälust ~360 KB ja Wi-Fi draiveril (C6) sai mälu otsa. Nüüd on LVGL-i mälu
  ja Wi-Fi puhvrid PSRAM-is; Wi-Fi, CAN ja SD saavad käivituda. Kontrollitud JC1060P470C plaadil.
- README: GPS on reliisifailis sees (GPIO32/33), mitte väljas.

## v0.5.1 – 2026-11-21
- Vaadete järjekord: RACE → RACE 2 → TÄNAV → ANALOOG → KIIRUS (siis GPS-i vaated, ANDMED, SEADED).
  Peidetud vaated ja viimati avatud vaade jäävad pärast uuendust samaks (salvestatakse vaate püsiva numbriga).

## v0.5 – 2026-11-21
- **Tänavarežiim** (SEADED → VAATED → Režiim: AINULT RADA / TÄNAV): ANALOOG ja TÄNAV vaates suunatuled (rohelised
  nooled), kaugtuled (sinine märk) ja läbisõit. Tuled tulevad otse plaadi GPIO-desse optroni kaudu (GPIO2/3/4),
  vt `docs/tanavareziim.md`. AINULT RADA režiimis on vaated samad nagu varem.
- **Vaadete uued nimed:** KELLAD → **TÄNAV**, TÄNAV → **RACE 2**, KAAR → **KIIRUS**, KLASSIKA → **ANALOOG**
  (järjekord ja peidetud vaated jäävad samaks).
- Simulaator: nupud **Suunatuli** (T), **Kaugtuled** (L) ja **Režiim** AINULT RADA / TÄNAV (M); nupud kahes reas,
  telefonis mitmes reas ja leht kerib.
- **Pinnid vaikimisi seadistatud** plaadi päise järgi: suunatuled/kaugtuled GPIO2/3/4, **GPS GPIO32 (RX) / GPIO33 (TX)**
  (varem vaikimisi väljas). README-s päise joonis (`docs/pinout.svg`) ja kogu ühenduste tabel.
- Uued juhendid: `docs/CAN-uhendus.md` (MaxxECU CAN ühendamine), `docs/tanavareziim.md` koos PC817 plaadi ühenduste
  joonisega (`docs/pc817-uhendus.svg`) ja `docs/R33-GTS-t.md` (README-s viited).
- GPS-i RX pinnil on sisemine pull-up (ilma moodulita ei loe õhus rippuv pinn müra).

## v0.4.6 – 2026-11-20
- KELLAD vaate keskosa (kellad, keskmine tulp, VESI/PAAK ribad) on kõrgemal: vahe olekulippude ja alumise
  reaga on võrdne. Hoiatusriba on selles vaates veidi kõrgemal, et see ei kataks ÕLI rida.

## v0.4.5 – 2026-11-20
- Veebilehe odomeeter lükkab vigase väärtuse tagasi (negatiivne, lõpmatu, „nan“ rikkusid veebilehe oleku).
- Wi-Fi nime ei saa veebilehel tühjaks teha.
- Veebilehe seadete väärtused on sama täpsusega nagu dashil (nt rõhk 1 komakohaga).
- Koodi koristus: kütusekulu arvutus, nupp, kaar ja paneel on ühes kohas; uus test veebi sisendile.

## v0.4.4 – 2026-11-20
- Demorežiim plaadil ei loe enam läbisõitu, mootoritunde ega reisi kütust ning ei kirjuta hoiatuste logi ega
  SD-kaardi logi (simulaatoris endiselt kirjutab).
- Seaded ja läbisõit jäävad alles ka siis, kui uuem versioon lisab neile välju (vanem salvestus loetakse sisse).
- Salvestatud rada aktiveerub ka siis, kui dash käivitati rajast kaugel (kontroll iga 10 s).
- ECU nuppude CAN-kaadrit ei kirjutata enam üle, kui siinil keegi kaadreid ei kinnita.
- „Vaheta käiku“ on alati vähemalt 100 rpm üle „Esimene tuli“ (võrdsed väärtused rikkusid RACE vaate tuled).
- KELLAD vaate ülerõhk järgib ühikute seadet (bar/psi).
- DIAG → KIIRUSE TEST ei peata enam ekraani (test käib logija taskis).
- Simulaatoritel üks ühine leht (`tools/sim/index.html`), testid `tools/test/run.sh`.
- Parandus: liiga pikk tekst (pikem kui sildi vahemälu) joonistati igas kaadris uuesti; nüüd ainult muutumisel
  (pikka teksti võrreldakse räsi järgi, nii et ka lõpu muutus jõuab ekraanile).

## v0.4.3 – 2026-11-19
- **Diagnostika** (SEADED → DIAG) paigalduseks ja vigade otsimiseks: CAN-kaadrid ID-de kaupa koos sagedusega
  (MaxxECU N/22), CAN kontrolleri olek, veaarvurid, bus-off ja kadunud kaadrid; GPS-i olek ja toorlaused;
  SD-kaardi maht ja kirjutuskiiruse test; vaba mälu ja käivituse põhjus. README-s veaotsingu tabel.
- SEADED vaates ei kata „ECU ÜHENDUS PUUDUB“ teade enam ekraani.

## v0.4.2 – 2026-11-19
- RADA vaade: nupp **MÄRGI START** (start/finiš joon otse RADA vaatest), raja kuju joonistub esimese ringi ajal GPS-i
  järgi, sektorid pannakse automaatselt; **SEKTORID** – S1 ja S2 lõpu saab kaardil puudutusega ise määrata,
  **AUTO** – tagasi automaatseks. Käsitsi sektorid jäetakse koos rajaga meelde.
- Simulaator: demo-auto sõidab ovaali asemel päris raja moodi ringil (~2,3 km: kurvid, juuspöörded, šikaan).

## v0.4.1 – 2026-11-19
- Telefoni veebileht: päises SimplDash logo (uus `docs/logo_web.svg` ilma tausta ja ääreta); logo ja menüü nupud
  on laias aknas samal joonel lehe sisuga.

## v0.4 – 2026-11-19
**NB:** välkmälu jaotus muutus (kaks püsivara pesa) – v0.3-lt uuendades laadi terve `simpldash-v0.4.bin` USB kaudu
aadressile 0x0 (see lähtestab püsimälu). Edaspidi saab uuendada telefonist (fail `simpldash.bin`), seaded ja läbisõit jäävad alles.
- **GPS 10 Hz:** moodul seadistatakse käivitusel (115200 baudi, RMC + GGA, 10 Hz; vajab GPS RX juhet), kiiruse
  automaatne tuvastus, mõõdetud sagedus SEADED → INFO.
- **Sõidulogi SD-kaardile** (TF-pesa): iga sõit eraldi CSV-faili, 20 Hz, ~27 ECU kanalit + GPS + hoiatused + ringid.
- **Ringiaeg:** jooksev vahe parima ringiga, sektorid S1–S3 (parimad sektorid), uus vaade **RADA** (raja kaart ja auto
  asukoht); rada jäetakse meelde ja ajavõtt algab samal rajal ise.
- **Hoiatused:** õlirõhu miinimum pöörete järgi (kõver), suur vilkuv täisekraani hoiatus (vesi, õlirõhk, kütuse rõhk,
  KNOCK; puudutus = kinnita), ECU veakood, 0,3 s viivitus piikide vastu, hoiatuste logi (40 viimast, püsimälus).
- **SEADED vaade** (vahekaardid ECU, SEADED, SÕIT, HOIATUSED, INFO; jaotiste kiirnupud, vaikeseaded): piirid, õlirõhu kõver, shift-light, pihustid, ühikud (°C/°F, bar/psi), ajavöönd, kiiruse allikas,
  logimine, Wi-Fi, ECU saatmine, vaadete peitmine – muudetavad ekraanil ja salvestatakse püsimällu; **SÕIT** (läbisõit,
  mootoritunnid, reis ja keskmine kütusekulu), **HOIATUSED** (logi), **INFO**.
- **Wi-Fi** (plaadi ESP32-C6): pääsupunkt „SimplDash“, telefoni veebileht http://192.168.4.1 – seaded, logifailide
  allalaadimine, hoiatuste logi, odomeeter, **püsivara uuendus Wi-Fi kaudu**.
- **MaxxECU:** kohandatud CAN-kanalid (kuni 8, `DASH_CUSTOM_CAN`) ja SEADED vaate esimene vahekaart **ECU** – nupud
  (LAUNCH, ANTI-LAG, tühikäigu tõstmine, SEADE, BOOST, VEOJÕUD), mis saadavad MaxxECU-le CAN-kaadri (MTune CAN inputs; vaikimisi väljas).
- KÜTUSE RÕHK hoiatuse vaikimisi piir 2,0 bar (oli 2,5 – tühikäigu vaakumiga tuli valehoiatus).
- Libistamine vahetab vaadet ka nuppude ja loendite pealt; puudutus nupul ei muuda heledust.
- Simulaator: nupud kahes reas, **Knock** (lüliti) ja **Käivitusekraan**; käivitusekraan ka lehe avamisel;
  telefoni veebileht aadressil /web; seaded ja logid jäävad meelde (`tools/sim/data/`).

### Teadaolevad piirangud
- Wi-Fi, SD-kaart, GPS-i seadistuskäsud ja CAN-i saatmine on testitud simulaatoris ja kompileerimisega, **mitte veel plaadil**.
- Wi-Fi vajab, et plaadi ESP32-C6-l oleks esp-hosted püsivara (Guition saadab selle tavaliselt kaasa).

## v0.3 – 2026-11-19
- Uus vaade **KLASSIKA**: 90ndate Jaapani sportauto stiilis osutitega kellad – spidomeeter (0–320 km/h),
  tahhomeeter (0–11 000 r/min, kollane/punane tsoon), vesi, hetke kütusekulu (L/100km, seistes L/h) ja õlirõhk.
  Käik ja kiirus väikestes akendes, DEMO/GPS märgutuled spidomeetris.
  Kütusekulu arvutatakse pihustite töötsüklist (`DASH_INJ_CC_MIN`, `DASH_CYLINDERS`; vaikimisi RB25DET 6 × 630 cc).
- RING vaates 4 + 4 näidikut külgedel (vaikimisi vesi, õli temp/rõhk, kütuse rõhk | kiirus, ülerõhk, AFR, aku;
  muuda `DASH_LAP_LEFT` / `DASH_LAP_RIGHT`). Hoiatusriba on RING vaates keskel.

## v0.2.1 – 2026-11-19 (algselt v0.21)
- GPS ikoon on igas vaates paremas servas, DEMO märk sellest vasakul.
- 0–100: GPS-i hüpped ja katkestused (kiirendus üle 60 km/h/s või üle 0,5 s vahe) ei anna enam vale tulemust.
- README pildid 0–100 ja RING vaadetest näidisandmetega.
- Simulaatoris (demo + GPS) märgitakse start/finiš joon automaatselt ja vaadetes on kohe varasemad
  demotulemused; demosõidu kiirendused ja ringid lisanduvad jooksvalt.

## v0.2 – 2026-11-19

**GPS** (valikuline): nt Ebyte E108-GN04G-TTL UART-i kaudu (pinnid `idf.py menuconfig` → SimplDash, vaikimisi väljas).
- GPS tugi (NMEA, nt Ebyte E108-GN04G-TTL): kiiruse allikas ECU / GPS / AUTO, GPS ikoon, kell.
- Uued vaated (ainult GPS-iga): 0–100 km/h aeg ja ringiaja taimer.
- Simulaatorites võlts-GPS (ovaalne rada) ning nupud GPS-i ja kiiruse allika jaoks.
- Parandus: mitu kiiret vaate vahetust (nt käivitusekraani ajal) liigutas ainult ühe vaate võrra.

### Teadaolevad piirangud
- GPS-i tugi on testitud simulaatorites (päris NMEA lausetega), aga **mitte veel päris GPS-mooduliga**.
- Mooduli uuendussageduse (nt 10 Hz) seadistamist veel pole – kasutatakse mooduli vaikeseadet.

## v0.1 – 2026-11-19

Esimene reliis.

**Riistvara:** Guition JC1060P470C-I-W-Y (ESP32-P4, 7" 1024×600 puuteekraan) + SN65HVD230 CAN-transiiver
(CAN TX = GPIO45, RX = GPIO46, valikuline vaate nupp GPIO47).

### Mis sees on
- **MaxxECU CAN:** MaxxECU Default 1.2/1.3 protokoll, 500 kbit/s; kõik 0x520–0x542 kaadrid, olekulipud
  (LAUNCH, ALS, LIMIT, KNOCK, LOG), ECU pöördepiir; bus-off korral taastub ise.
- **Viis vaadet**, vahetus libistades või nupuga, sujuv üleminek, viimane vaade jäetakse meelde:
  RACE, KELLAD, KAAR, TÄNAV, ANDMED (min/max tipud).
- **Hoiatused** (vesi, õli temp/rõhk, aku, kütuse rõhk, EGT): ribateade ja punane raam kõigis vaadetes.
- **Shift light'id** ja tahhomeetrid (sinine → kollane → punane, käiguvahetuse hetkel vilgub siniselt).
- **Käivitusekraan** SimplDashi logoga (2 s) ja tulede testiga.
- **Heledus** puudutusega (100/50/20 %), **demorežiim** (hoia 3 s), "ECU ühendus puudub" teade.
- Kõik seaded ühes failis: `main/dash_config.h`.
- **Simulaatorid:** brauseris (https://1mreausta.github.io/SimplDash/), Macis (`tools/sim/run.sh`) ja
  piltide eelvaade (`tools/preview/build.sh`).

### Teadaolevad piirangud
- Päris plaadil ja autos **pole veel testitud** – kood on kontrollitud kompileerimise, simulaatorite ja
  dekoodri testidega. Esimesel käivitusel jälgi `idf.py monitor` väljundit.
- Ainult MaxxECU Default CAN protokoll (kohandatud CAN-kaadreid veel ei toetata).
