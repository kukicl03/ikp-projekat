# Dnevnik odluka

## Zahtevi zadatka i dizajna

- Tim ima dva člana. Ciljna platforma je Windows sa Visual Studiom i WinSock2.
- Dozvoljeni su C ili C++. Sve strukture pišemo samostalno, bez STL-a.
  Svaka dobija zasebne testove. Zajednički kod pripada bibliotekama.
- Biblioteka prenosi poruke i fajlove u segmentima uz CRC, pojedinačne
  ACK potvrde, ponovna slanja i klizajuće prozore.
- Svaka aplikacija ima glavnu i protokolsku nit. Dizajn redova, prozora
  i gašenja opisan je u [planu](plan.md).

## Izbori za početnu konfiguraciju

| Datum | Izbor | Obrazloženje |
| --- | --- | --- |
| 2026-12-15 | C++17, Visual Studio 2022, x64 | Zadatak predviđa odvojene `.h` i `.cpp` fajlove. Destruktor objekta može da zatvori soket i pri ranom izlasku iz funkcije. |
| 2026-12-15 | CMake i CTest | Jedan opis projekta generiše Visual Studio rešenje i omogućava pokretanje istih provera u CI-ju. |
| 2026-12-15 | Posebni ciljevi `structures`, `network` i `reliable_udp` | Jedna implementacija za obe aplikacije. Strukture i parametri mogu da se provere odvojeno od WinSock2. |
| 2026-12-15 | Lokalna adresa i automatski dodeljeni portovi za početne provere | Provere ne zahtevaju slobodan unapred odabran port ni drugi računar. |

## Radne vrednosti

[Config.h](../protocol/Config.h) postavlja segment na 1024 B, prozor na
8 segmenata, čekanje ACK na 250 ms, najviše 8 pokušaja i ukupni rok na
120 s. [BufferPool.h](../structures/BufferPool.h) rezerviše 64 bloka
od po 1400 B. Lista slobodnih indeksa omogućava uzimanje i vraćanje
jednog bloka bez nove alokacije.

Ove vrednosti služe za početne provere. Optimalan prozor utvrđuje se
merenjem. Pre implementacije treba dogovoriti tačan zapis zaglavlja,
varijantu CRC-a, granicu veličine poruke, kapacitete redova i trajanje
evidencije završenih prenosa. Za sledeće odluke upisati datum, autora,
izbor i razlog.
