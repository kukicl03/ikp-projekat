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
merenjem. Kapacitete redova i trajanje evidencije završenih prenosa
treba utvrditi pri implementaciji odgovarajućih celina.

## Format datagrama v1

Zaglavlje zauzima 28 bajtova. Sva višebajtna polja zapisuju se u mrežnom
redosledu bajtova (big-endian), nezavisno od rasporeda C++ strukture.

| Ofset | Bajtovi | Polje |
| --- | --- | --- |
| 0 | 2 | Oznaka `IK` (hex `49 4B`) |
| 2 | 1 | Verzija `1` |
| 3 | 1 | Tip `1` za DATA, `2` za ACK |
| 4 | 8 | Nenulti identifikator prenosa |
| 12 | 4 | Redni broj segmenta (od nule) |
| 16 | 4 | Veličina cele poruke |
| 20 | 2 | Dogovorena veličina korisnih podataka punog segmenta |
| 22 | 2 | Broj korisnih bajtova u konkretnom datagramu |
| 24 | 4 | CRC-32/ISO-HDLC |
| 28 | 0–1372 | Korisni podaci |

CRC koristi reflektovani polinom `0xEDB88320`, početnu vrednost i završni
XOR `0xFFFFFFFF`. Računa se preko bajtova zaglavlja 0–23 i korisnih
podataka. Datagramska dužina mora odgovarati zaglavlju.

DATA segment pripada poruci do 16 MiB, što obuhvata predloženi test
fajlom od 10 MB. Ofset za sastavljanje je redni broj puta veličina
punog segmenta. Poslednji segment može biti kraći. Prazna poruka ima
jedan DATA bez korisnih bajtova i sa rednim brojem nula. Svi segmenti
istog prenosa treba da imaju jednake ukupnu veličinu poruke i veličinu
punog segmenta. Prijemna nit proverava tu doslednost u evidenciji prenosa.

ACK koristi identifikator prenosa i redni broj, dok su sva tri polja
veličine nula. Predajna nit proverava adresu i port izvora i poredi ACK
sa zapisom aktivnog prozora pomoću `matchesAck`. Oštećeni ili neispravni
datagrami se odbacuju bez ACK-a.

Ceo datagram staje u jedan postojeći blok od 1400 B. Kodek koristi
bafer pozivaoca, bez alokacije. Dekodirani pogled na podatke važi dok
je datagram dostupan.

## Red između niti

Pošiljalac i primalac koriste po jedan `MessageQueue` iz biblioteke
`structures`. Red ima osam mesta u kružnom nizu. Uspešan `push`
prenosi vlasništvo nad baferom na red, a `pop` ga predaje drugoj niti.
Poruka zadržava kompletan bafer, koji se alocira jednom po poruci.

Kritična sekcija štiti niz i indekse, dva semafora broje poruke i
slobodna mesta, a događaj za gašenje budi niti na oba kraja reda.
`close` odbija nove upise i ostavlja zatečene poruke dostupnim za
čitanje. Kod koji upravlja nitima zatvara red, čeka završetak niti, pa
uništava red. Preostale bafere tada oslobađa sam red.

## Predajni prozor

Jedan `SendWindow` obrađuje jedan aktivni prenos i pozajmljuje njegov
bafer do završetka. Kružno indeksira zapise po rednom broju i zadržava
razmak od prvog nepotvrđenog segmenta do kraja prozora. ACK primljen
van redosleda oslobađa blok iz pool-a, a prozor se pomera tek kada je
potvrđen neprekidan niz od početka.

Predajna nit koristi isti monotoni sat za `start`, `sendPending` i
`acknowledge`. Poziva `sendPending` posle potvrde ili isteka periodičnog
čekanja u `select`. Funkcija za slanje mapira uspešan `sendto` u
`sent`, `WSAEWOULDBLOCK` u `wouldBlock`, a ostale greške u `error`.
Samo stvarno poslati datagram troši pokušaj i pokreće rok za ACK.

Predajna nit proverava adresu i port primaoca i dekodira ACK pre
prosleđivanja prozoru. Identifikator prenosa mora da bude različit
za uzastopne prenose do istog primaoca. Pri gašenju nit može pozvati
`cancel` i osloboditi bafer poruke.
