# Stoppunkt 4: vei A for lyd- og videosamtaler

FjordMeet 0.11 har en testside for vei A: serverens egen samtaleside i
Sailfish sin WebView (Gecko), med mikrofon og kamera. Målet er å avgjøre om
samtalene skal bygges på vei A, B eller C (se [PLAN.md](PLAN.md)), og å
skrive ned beslutningen med målinger her.

## Slik tester du

1. Åpne en samtale i FjordMeet, dra opp menyen nederst og velg **«Samtale i
   nettvisningen (test)»**.
2. Første gang må du logge inn på serveren i nettvisningen. Innloggingen
   huskes etterpå.
3. Når Gecko spør om mikrofon og kamera, velg «Tillat». Kryss gjerne av for
   «Husk for dette nettstedet».
4. Trykk ▶ på linjen øverst for å starte målingen. Linjen viser tid, appens
   CPU, trafikk inn og ut og batteri.
5. Start eller bli med i samtalen på Talk-siden, og la den gå minst 5 minutter
   (gjerne 15).
6. Trykk på linjen for å se alle målingene. Skriv notater (nett, én til én
   eller gruppe, lyd- og bildekvalitet, brudd), og velg **«Kopier
   resultatet»** i menyen. Lim det inn i tabellen under eller i en melding.

Tips:

- **wlan0** er wifi, **rmnet…** er mobilnett.
- Appens CPU er i prosent av én kjerne og kan gå over 100 % på en telefon med
  flere kjerner. Telefonens CPU er i prosent av alle kjernene.
- Skjermen holdes på mens målingen går.
- Sier Talk at nettleseren ikke er støttet, noter det, og prøv å fortsette
  hvis siden tilbyr det.

## Det som skal testes

| # | Nett | HPB | Samtale | Lyd | Video | Merknad |
|---|---|---|---|---|---|---|
| 1 | Wifi | Uten | Én til én | | | |
| 2 | Wifi | Uten | Gruppe (3) | | | |
| 3 | Mobil | Uten | Én til én | | | |
| 4 | Wifi | Med | Én til én | | | |
| 5 | Wifi | Med | Gruppe (3) | | | |
| 6 | Mobil | Med | Én til én | | | |

Om serveren har HPB, står under «Signaleringsserver (HPB)» på
målesiden. Har du ingen server med HPB, hopp over 4–6 og noter det.

For hver test, noter:

- Kommer samtalen i gang? Hvor lang tid tar det?
- Lyd begge veier? Ekko? Kommer lyden fra øretelefonen eller høyttaleren?
- Bilde begge veier? Front- og bakkamera?
- Brudd eller frys i løpet av samtalen?
- Hva skjer når skjermen slukkes, eller når du bytter til en annen app?
- Målingene: CPU, minne, trafikk, batteri over tid.

## Resultater

(Lim inn «Kopier resultatet» fra hver test her.)

## Beslutning

- **Vei A** hvis lyd og bilde virker stabilt både med og uten HPB, og CPU og
  batteri er akseptable. Da bygges 0.12–0.15 rundt nettvisningen, med det
  Sailfish-tilpassede vi får til rundt den: ringing, varsler og cover.
- **Vei B** (GStreamer webrtcbin) hvis Gecko ikke får til lyd eller bilde,
  eller bruker for mye strøm. Det er mye mer arbeid.
- **Vei C** (libwebrtc) bare hvis B ikke lar seg gjøre.

Beslutning: _ikke tatt ennå_
