# FjordMeet – utviklingsplan

En Sailfish OS-klient for [Nextcloud Talk](https://github.com/nextcloud/spreed):
samtaler, chat, filer, varsler og lyd- og videosamtaler mot din egen
Nextcloud-server.

Planen bygger på mockupene `talk-1.png` (A–D) og `talk-2.png` (E–H) i
`docs/mockups/`.

**Bestemt 20. desember 2026:** navnet er **FjordMeet** (pakken
`harbour-fjordmeet`), og lisensen er **GPL-3.0-or-later**.

---

## 1. Lisens og navn

### Hva lisensene sier

| Kode | Lisens | Betydning for appen |
|---|---|---|
| Talk på serveren («spreed»: PHP og Vue) | AGPL-3.0 | Vi bruker **ikke** koden. En klient som bare snakker med serveren gjennom de dokumenterte API-ene, er ikke et avledet verk, og da gjelder ikke AGPL for appen |
| Talks dokumentasjon av API-ene (`docs/` i spreed) | AGPL-3.0 | Vi leser den for å vite hvordan API-ene virker, men kopierer ikke tekst eller kode fra den |
| Talk for Android (nextcloud/talk-android) | GPL-3.0 (filene sier «or later») | Den beste kilden til hvordan en mobilklient håndterer chat, signalisering og WebRTC. Med GPL-3.0-or-later kan vi lære av logikken og ta med kode derfra, med kreditering i NOTICE |
| Talk for iOS | GPL-3.0 | Som over |
| Talk Desktop (nextcloud/talk-desktop) | AGPL-3.0 | Bruker serverens webkode. Brukes ikke |
| Talks webgrensesnitt lastet fra serveren i en WebView | AGPL-3.0, men på serveren | Å vise serverens egne sider i appen er ikke å distribuere koden. Blir JavaScript fra Talk **pakket inn i appen**, må hele appen være AGPL. Det gjør vi ikke |
| Nextclouds egne API-er (Login Flow v2, OCS, WebDAV, deling, varsler, notify_push) | Åpne protokoller | Fritt å bruke |
| Den eksisterende Sailfish-klienten (blizzz/harbour-nextcloud-talk) | Ikke bekreftet | Lisensen må sjekkes før vi ser på koden. Til da holder vi den utenfor, som vi gjorde med harbour-mattermost for FjordTalk |

### Valgt: GPL-3.0-or-later

1. **Den passer med Talk for Android.** Android-appen er den nærmeste
   modellen for en mobilklient, særlig for samtaler: signalisering, ICE og
   TURN, og hva som skjer når nettet bytter mellom wifi og mobil. Med
   GPL-3.0-or-later kan vi bruke logikken og koden derfra lovlig. Med MIT
   eller Apache-2.0 kan vi ikke det.
2. **Serverens AGPL treffer ikke appen** så lenge vi bare bruker API-ene og
   aldri pakker Talks webkode inn i appen.
3. **Bibliotekene vi kan trenge til samtaler passer med GPL-3.0:** libwebrtc
   (BSD) og GStreamer med webrtcbin (LGPL).
4. **Forbedringer forblir åpne.** En lukket fork av appen er ikke lov.
5. **Det er samme lisens som FjordBoard og PixelFish**, så reglene er de samme
   i alle prosjektene.

Apache-2.0, som FjordTalk har, er også mulig hvis vi holder oss helt til
API-ene og aldri bruker noe fra Android-appen. Det gir et mer åpent prosjekt,
men mister den viktigste kilden til hjelp med samtalene.

### Navnet: FjordMeet (valgt i stedet for «Collab»)

**Det er lov, men jeg fraråder det.**

- **Det er lov** etter Nextclouds regler. De forbyr bare «Nextcloud» i navnet
  på apper fra andre, og krever at appen sier at den ikke er den offisielle
  klienten.
- **Forveksling med Collabora:** Collabora Online er kontorpakken i Nextcloud
  (Nextcloud Office). «COLLABORA» er et registrert varemerke. «Collab» er ikke
  likt, men det er i samme felt og i samme økosystem, og det er forveksling
  som teller i varemerkerett.
- **Et vanlig ord er vanskelig å finne og kan ikke beskyttes:** Et søk på
  «collab» i OpenRepos, Chum eller på nettet gir mange treff, blant annet
  Google Colab og den nedlagte Collab-appen fra Meta. Et så vanlig ord kan
  ikke registreres som varemerke, så andre kan også bruke det.
- **Navnet sier ikke hva appen gjør**, nemlig chat og samtaler.
- **Unngå også «Talk»** i navnet. «Nextcloud Talk» er produktnavnet, og
  FjordTalk er allerede navnet på Mattermost-klienten din.

**Forslag i samme familie som de andre appene dine:**

| Navn | Fordel | Ulempe |
|---|---|---|
| FjordChat | Sier hva appen er mest brukt til. Passer med FjordBoard og FjordOffice | Sier ikke at den også kan ringe |
| **FjordMeet** (valgt) | Får fram møter og samtaler | Chat er det som brukes mest |
| Fjordprat | Norsk og særpreget | Vanskelig for dem som ikke snakker norsk |

Før 0.1 søker vi etter «FjordMeet» i OpenRepos, Chum, GitHub og EUIPO.

---

## 2. Finnes det fra før?

- **harbour-nextcloud-talk** av Arthur Schiwon (blizzz), som selv er
  Nextcloud-utvikler, ligger på Codeberg og OpenRepos.
  - Den siste utgaven er 1.0.4 fra 2022, og den er beskrevet som tidlig.
  - Brukere melder at flere kontoer ikke virker, og at samtalene ikke vises
    etter innlogging.
  - Den har ingen lyd- eller videosamtaler.
  - Det har vært arbeid på integrasjon med Meldinger-appen.
- **Kommunicator** (Codeberg) er en fork for Linux på mobil og skrivebord med
  Kirigami, som igjen bygger på blizzz sin app.
- **Jolla har gjort Nextcloud-kontoen i Sailfish åpen kildekode** (oktober og
  november 2025). Det gjør det mulig å bruke kontoen som allerede er satt opp
  i Innstillinger → Kontoer, i stedet for en egen innlogging.

**Anbefaling:** Lag et nytt prosjekt med samme oppbygging som FjordBoard: C++
med lokal database og synkronisering, som virker godt. Sjekk lisensen på
blizzz sin app. Er den GPL-kompatibel, kan vi spørre ham om å samarbeide.

---

## 3. Rammer

| Valg | Forslag | Hvorfor |
|---|---|---|
| Teknikk | QML og Silica, kjernen i C++ | Som FjordBoard: rask, ser ut som en vanlig Sailfish-app, og det meste av koden kan gjenbrukes |
| Plattform | Sailfish OS 5.0 eller nyere, aarch64 og armv7hl | Samtalene kan kreve en nyere Gecko. Det avgjøres i stoppunkt 4 |
| Server | Nextcloud med Talk. Støtten for eldre Talk-versjoner settes etter hvilke funksjoner `spreed.features` sier at serveren har | Talk endrer API-et ofte. Appen sjekker funksjonene, ikke versjonsnummeret |
| Innlogging | Login Flow v2 og app-passord i Sailfish Secrets (som FjordBoard). Senere: bruk Sailfish sin Nextcloud-konto | Ferdig og testet i FjordBoard |
| Distribusjon | Chum og OpenRepos | En bakgrunnstjeneste for varsler, og samtaler i en WebView, er ikke tillatt i Harbour |

---

## 4. Arkitektur

```
┌────────────────────────────────────────────────────────────────────┐
│  QML / Silica                                                      │
│   Samtaler (A) · Chat (B) · Samtale (C) · Meny (D) · Om samtalen (E)│
│   Ny samtale (F) · Cover og deling (H) · Innstillinger              │
│        │ modeller (QAbstractListModel)                              │
│        ▼                                                           │
│  C++-kjerne                                                        │
│   Accounts      Login Flow v2, Secrets (fra FjordBoard)            │
│   TalkClient    OCS: rom, chat, deltakere, reaksjoner, avstemninger │
│   Store         SQLite: samtaler, meldinger, deltakere             │
│   ChatSync      lang polling (lookIntoFuture), ulest, lest-markører │
│   Uploader      WebDAV + deling til samtalen                        │
│   CallEngine    signalisering + WebRTC (se under)                   │
├────────────────────────────────────────────────────────────────────┤
│  Bakgrunnstjeneste (systemd --user)                                │
│   Notifier      notify_push eller varsel-API → Nemo-varsler, ringing │
└────────────────────────────────────────────────────────────────────┘
```

### API-ene vi bruker

Endepunktene sjekkes mot Talks dokumentasjon i trinn 0.2, fordi versjonene
endrer seg.

| Hva | Endepunkt (OCS, under `/ocs/v2.php/apps/spreed/api/`) |
|---|---|
| Samtaler | `v4/room`, `v4/room/{token}`, favoritt, varslingsnivå, lobby |
| Chat | `v1/chat/{token}`: hent historikk, lang polling med `lookIntoFuture=1` og `lastKnownMessageId`, send, svar, rediger, slett, lest-markør |
| Reaksjoner | `v1/reaction/{token}/{messageId}` |
| Deltakere | `v4/room/{token}/participants` |
| Avstemninger | `v1/poll/{token}` |
| Samtaler (lyd og video) | `v4/call/{token}` (bli med, forlat), `v3/signaling/settings` |
| Avatarer | `v1/room/{token}/avatar`, `/index.php/avatar/{uid}/{size}` |
| Filer | WebDAV til Talk-mappen og deling til samtalen (OCS files_sharing) |
| Varsler | `/ocs/v2.php/apps/notifications/api/v2/notifications`, og notify_push over websocket når serveren har det |

### Chat i sanntid

- **Lang polling:** Appen spør `chat/{token}?lookIntoFuture=1` med en
  tidsgrense på 30 sekunder. Serveren svarer med én gang når det kommer en ny
  melding, og ellers med 304 når tiden er ute. Dette er slik Talk selv gjør
  det uten HPB.
- **Den åpne samtalen** blir lyttet på slik. Samtalelisten oppdateres ved
  oppstart, når appen kommer fram igjen, og når den blir trukket ned.
- **«Ola skriver …»** finnes bare med HPB, Talks egen signaleringsserver. Uten
  HPB vises det ikke.
- **Lagres på telefonen:** Meldinger lagres i SQLite og vises med det samme.
  Meldinger som sendes uten nett, legges i en kø og sendes når nettet er
  tilbake.

### Varsler

Sailfish har ingen push-tjeneste som Google FCM. Det er tre måter å løse det
på:

1. **notify_push** (Nextclouds egen push over websocket). Det er raskt og
   bruker lite batteri, men krever at administratoren har installert det.
2. **Spørre varsel-API-et** hvert 1.–15. minutt fra en bakgrunnstjeneste. Det
   virker på alle servere, men varslene kommer senere.
3. **Bare mens appen er åpen.** Det er enklest, men ikke godt nok for en
   chat-app.

**Valg:** Bruk 1 når serveren har det, og 2 ellers. Bakgrunnstjenesten er en
`systemd --user`-tjeneste med egen Sailjail-profil. Varslene er Nemo-varsler
med «Svar». En innkommende samtale ringer med ngfd, som en telefon (mockup G).

### Lyd- og videosamtaler: den store risikoen

Talk bruker WebRTC, med signalisering enten gjennom serveren (polling) eller
gjennom HPB (websocket). Sailfish har ikke noe ferdig WebRTC-bibliotek for
apper. Det er tre veier:

| Vei | Hvordan | Fordel | Ulempe |
|---|---|---|---|
| **A. Sailfish WebView** (Gecko) | Serverens egen samtaleside i en WebView, med mikrofon og kamera gjennom Gecko | Minst arbeid. Talk sin egen kode gjør jobben, også med HPB, skjermdeling og bakgrunnsbilder | Avhenger av at WebRTC i Sailfish sin Gecko virker godt, og ser mindre ut som en vanlig Sailfish-app. Lydvalg (øre eller høyttaler) er vanskeligere |
| **B. GStreamer webrtcbin** (LGPL) | Egen signalisering i C++ (etter Talks dokumentasjon og Android-appen), lyd og bilde gjennom GStreamer og gst-droid | Ekte Sailfish-app med full kontroll over lyd og kamera | Mye arbeid. webrtcbin må kanskje pakkes med appen |
| **C. libwebrtc** (Google, BSD) | Som B, men med Googles bibliotek | Det samme som Android-appen bruker | Svært tungt å bygge for Sailfish. Store binærfiler |

**Valg:** Prøv vei A først, i stoppunkt 4. Holder den ikke, går vi over til
vei B. Vei C bare hvis B ikke strekker til. Chatten skal være ferdig og nyttig
før samtalene begynner, så appen har verdi selv om samtalene tar tid.

---

## 5. Trinn

Hvert trinn er en versjon (trinn N = 0.N). Rettelser blir 0.N.1, 0.N.2.

### Del A – Lese (0.1–0.5)

| Trinn | Innhold | Mockup | Ferdig når |
|---|---|---|---|
| **0.1** | Rammen: app, ikon, Om-side med lisens og NOTICE, cover, bygg i GitHub Actions for aarch64 og armv7hl | | RPM-er bygges ved push |
| **0.2** | Innlogging med Login Flow v2, app-passord i Secrets (fra FjordBoard). Sjekk av kapabiliteter (`spreed.features`, `config`). Utlogging | | Innlogging mot din server og en testserver. Server uten Talk gir en tydelig melding |
| **0.3** | Samtalelisten: avatarer, siste melding, uleste, @-omtaler, favoritter, pågående samtale, søk. Lokal database | A | Listen vises med det samme fra databasen |
| **0.4** | Lese chat: historikk med blaing bakover, dagsskille, systemmeldinger, omtaler og filer i teksten, svar med sitat, reaksjoner, Markdown (fra FjordBoard) | B | **Stoppunkt 1:** en samtale med 5000 meldinger ruller uten hakk. **Bestått 20. desember 2026:** rulletesten i 0.4 ble testet på telefonen, og rullingen var «imponerende bra» |
| **0.5** | Sanntid: lang polling i den åpne samtalen, lest-markør, uleste oppdateres. Viser når du er uten nett. («Skriver …» med HPB er flyttet til 0.11, fordi det trenger den samme websocketen som samtalene) | B | Melding fra nettet vises på telefonen innen to sekunder |

### Del B – Skrive (0.6–0.10)

| Trinn | Innhold | Mockup | Ferdig når |
|---|---|---|---|
| **0.6** | Sende: tekst, @-omtale med forslag, svar, rediger og slett egne meldinger, reaksjoner, kopier, marker som ulest. Kø uten nett | B, D | **Stoppunkt 2:** send i flymodus, og meldingen kommer fram når nettet er tilbake, uten duplikater |
| **0.7** | Filer: bilder med forhåndsvisning, last ned og åpne, del fra Galleri, Filer og Kamera (Sailfish-deling), talemeldinger | B, H | Et bilde delt fra Galleri vises i samtalen på nettet |
| **0.8** | Varsler: bakgrunnstjeneste (notify_push eller polling), Nemo-varsler med «Svar», cover med uleste, Ikke forstyrr | G, H | **Stoppunkt 3:** målt batteribruk over 24 timer med tjenesten på |
| **0.9** | Samtaler: ny privat, gruppe- og åpen samtale, deltakere og roller, gjester, varslingsnivå, favoritt, arkiver, forlat og slett, lobby, åpne samtaler | E, F | Alt i E og F virker mot din server |
| **0.10** | Mer i chatten: avstemninger (se og stemme), oversikt over det som er delt (media, filer, lenker), søk i meldinger, videresend | D, E | |

### Del C – Lyd- og videosamtaler (0.11–0.18)

| Trinn | Innhold | Mockup | Ferdig når |
|---|---|---|---|
| **0.11** | «Skriver …» over HPB-websocketen (fra 0.5). **Stoppunkt 4: forsøk med vei A.** Talks samtaleside i Sailfish WebView med mikrofon og kamera. Test med og uten HPB, på wifi og mobilnett | C | Beslutning: vei A, B eller C, skrevet ned med målinger |
| **0.12** | Lydsamtaler, én til én og i gruppe: bli med og forlat, ringing inn og ut (ngfd), øre eller høyttaler, nærhetssensor, demp | C, G | En samtale på 30 minutter uten brudd |
| **0.13** | Video: fram- og bakkamera, ruter (C), den som snakker får ramme, liggende visning. *Bygget på vei A (21.12.2026): samtalesiden i nettvisningen, kamera og mikrofon gis automatisk til egen server, kameravalg i Settings, samtalelinje med Forlat, cover under samtale.* | C | |
| **0.14** | Innlogging med QR-koden for et app-passord fra Nextcloud (Innstillinger > Sikkerhet): skann med kamera, les fra et bilde, eller lim inn nc://login/-lenken. Egen QR-leser (GPL), ingen fremmed bibliotek. *Lagt inn 21.12.2026 etter ønske; trinnene etter er flyttet ett ned.* | | Innlogging med QR-kode virker på telefonen |
| **0.15** | Status «I møte» fra kalenderen i Nextcloud: Nextcloud 28 og nyere setter det når statusen hentes, så FjordMeet spør hvert 5. minutt (også i bakgrunnen) og viser «I møte» med kalenderikon. Valg i Innstillinger. Bare Nextcloud 28 og nyere. *Lagt inn 22.12.2026 etter ønske; trinnene etter er flyttet ett ned.* | | Statusen blir «I møte» når et møte i kalenderen begynner, og går bort når det slutter |
| **0.16** | «Sett opp et møte» i samtalens meny: tittel, dag, start, varighet, kalender, hvem som inviteres og beskrivelse. Talk lager hendelsen med samtalelenken og sender invitasjoner på e-post (Talk 21 / Nextcloud 31, for moderatorer). *Lagt inn 22.12.2026 etter ønske; trinnene etter er flyttet ett ned.* | | Et møte satt opp fra telefonen står i kalenderen, og deltakerne får invitasjon |
| **0.17** | Se skjermdeling fra andre, rekk opp hånden, reaksjoner i samtalen, melding om opptak | C | |
| **0.18** | Robusthet: bytte mellom wifi og mobil under samtalen, TURN, samtale i bakgrunnen, Bluetooth-headset | | **Stoppunkt 5:** samtale mens telefonen bytter nett |

### Del D – Sailfish og ferdigstilling (0.19–1.0)

| Trinn | Innhold |
|---|---|
| **0.19** | Bruke Sailfish sin Nextcloud-konto (åpen kildekode fra 2025) som alternativ til egen innlogging. Flere kontoer |
| **0.20** | Språk: norsk bokmål fra start, så finsk, svensk og tysk. Tilgjengelighet. Nettbrett-oppsett med samtaleliste og chat side om side |
| **0.21** | Testing mot Nextcloud og Talk i Docker i GitHub Actions: logg inn, send, motta, filer |
| **0.22** | Valgfritt: integrasjon med Meldinger-appen (commhistory), etter hva blizzz har lært |
| **1.0** | Utgivelse i Chum og OpenRepos, med skjermbilder, beskrivelse og NOTICE |

---

## 6. Sailjail-tillatelser

| Tillatelse | Brukes til | Fra trinn |
|---|---|---|
| Internet | Serveren | 0.2 |
| Secrets | App-passordet | 0.2 |
| Pictures, Documents, Downloads | Dele og lagre filer | 0.7 |
| Microphone | Talemeldinger, samtaler | 0.7 / 0.12 |
| Camera | Ta bilde, video i samtaler, skanne QR-kode for innlogging | 0.7 / 0.13 / 0.14 |
| Notifications | Varsler fra bakgrunnstjenesten | 0.8 |
| Audio | Ringing og lydvalg i samtaler | 0.12 |
| WebView | Vei A for samtaler | 0.11 |

---

## 7. Testing

- **Testserver:** Nextcloud med Talk i Docker, med og uten HPB
  (nextcloud-spreed-signaling) og med en TURN-server (coturn). En egen
  testkonto på serveren din.
- **Gjenbruk fra FjordBoard:** QML-sjekken (`tools/check-qml.sh`) og testene
  for databasen (`tools/run-tests.sh`).
- **Hver stoppunkt** måles på en ekte telefon. Resultatet skrives inn i
  planen.

---

## 8. Risiko

| Risiko | Sannsynlighet | Konsekvens | Tiltak |
|---|---|---|---|
| WebRTC i Sailfish sin Gecko holder ikke | Middels til høy | Ingen samtaler med vei A | Stoppunkt 4 tidlig i del C. Vei B som reserve. Chatten er nyttig alene |
| Varsler bruker for mye batteri | Middels | Folk slår dem av | notify_push først, polling med lengre intervall, målt i stoppunkt 3 |
| Talk endrer API-et | Høy (flere utgaver i året) | Funksjoner slutter å virke | Sjekk `spreed.features`, test mot to Talk-versjoner i Actions |
| Store samtaler blir trege | Middels | Hakking | Modeller i C++, SQLite, hent historikk i biter (stoppunkt 1) |
| Lyd i samtaler går feil vei (øre eller høyttaler, Bluetooth) | Middels | Dårlig samtale | PulseAudio-roller og ngfd som Sailfish sin egen telefonapp, testet i 0.12 |
| Navnet «FjordMeet» kolliderer med et annet | Lav | Må bytte navn senere | Søk i OpenRepos, Chum, GitHub og EUIPO før 0.1 |

---

## 9. Åpne valg

1. ~~Navn~~: **FjordMeet** (bestemt).
2. ~~Lisens~~: **GPL-3.0-or-later** (bestemt).
3. **Laveste Sailfish-versjon:** 5.0 eller nyere, avhengig av Gecko og
   WebRTC i stoppunkt 4.
4. **Samarbeid med blizzz:** spørre om lisensen og om han vil være med.
5. **Testserver med HPB:** har jobben eller du en server med
   nextcloud-spreed-signaling, eller skal vi sette opp en i Docker?

## Min konto (0.12.4)

Mockup I–K i [mockups/account.png](mockups/account.png): Min konto, status og veien dit. Bygget i 0.12.4, unntatt linjen om signalserveren (HPB): den er bare kjent per samtale.
