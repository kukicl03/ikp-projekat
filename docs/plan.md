# Plan razvoja za tim 25

Zadatak 25 iz `projekat-25.pdf` određuje zahteve predmeta. Tok podataka i
podela posla između niti prate `Dokumentacija dizajna.pdf` i dijagram
[`Dizajn figma.png`](arhitektura.png).

## 0. Početna konfiguracija

Pošiljalac i primalac dele biblioteku `reliable_udp`, a ona koristi
biblioteke za strukture podataka i WinSock2. Prva verzija sadrži proveru
parametara, pool memorijskih blokova i proveru rada lokalnih soketa.
Komande za izgradnju i testove su u [README-u](../README.md).

## 1. Format segmenta i potvrde

[Zajednički format DATA i ACK paketa](decisions.md#format-datagrama-v1)
implementiran je u biblioteci `reliable_udp`. Obe strane koriste
`Packet.h` za serijalizaciju i proveru paketa. CTest `packet_format`
proverava kraći poslednji segment, skraćen datagram, netačnu dužinu,
izmenjene bajtove i ACK za pogrešan prenos.

## Podela rada posle formata paketa

| Ko | Zaduženje | Kriterijum za spajanje |
| --- | --- | --- |
| Luka | Zajednički kružni red sa kritičnom sekcijom i semaforima, ulaz poruke ili fajla i predajna nit | Testovi punog i praznog reda i buđenja pri gašenju. Predajni prozor uzima blokove iz pool-a, šalje više segmenata, prihvata ACK za konkretan segment i prekida po isteku roka ili broja pokušaja. |
| Matija | Prijemna nit, prijemni prozor, sastavljanje poruke, deduplikacija i izlaz poruke ili fajla | Testovi segmenata van redosleda i ponovljenog završnog segmenta. Ispravan segment se potvrđuje kad je prihvaćen, a kompletna poruka se isporučuje jednom. |
| Obojica | Povezivanje aplikacija, gašenje, merenja i predaja | Lokalni prenos, Clumsy, oko 10.000 zahteva, dva dogovorena stres testa i provera curenja resursa. |

Luka prvo izdvaja interfejs reda za oba smera. Matija u međuvremenu može
da radi na prijemnom prozoru uz `Packet.h` i postojeći pool. Pre spajanja
aplikacija zajedno dogovoriti kapacitet redova, portove, način odabira
izlaza za poruku ili fajl i trajanje evidencije završenih prenosa.

## 2. Redovi i niti

| Aplikacija | Glavna nit | Protokolska nit |
| --- | --- | --- |
| Pošiljalac | Čita poruku ili fajl i stavlja zahtev u kružni red za slanje. | Preuzima zahtev, deli ga na segmente, šalje ih i prati ACK i rokove. |
| Primalac | Iz kružnog reda završenih poruka preuzima celu poruku i prikazuje je ili čuva kao fajl. | Prima datagrame, proverava format i CRC, potvrđuje segmente i sastavlja poruku. |

Zajednički [red između niti](decisions.md#red-između-niti) je
implementiran. Sledeće je povezivanje reda sa glavnom i protokolskom
niti obe aplikacije. Pri povezivanju treba odabrati rok čekanja na
pun red i način reagovanja na iscrpljen pool.

**Provera** za svaki red pokriva prazan i pun red, prelazak preko kraja
niza, redosled poruka i buđenje niti pri gašenju.

## 3. Klizajući prozori

Svaka protokolska nit upravlja svojim prozorom i sopstvenim pool-om.
Za svaki segment pozajmljuje blok iz pool-a i po završetku ga vraća.
Neblokirajući soket i `select` sa vremenskim ograničenjem omogućavaju
redovnu proveru rokova i zahteva za gašenje.

**Predajni prozor** implementiran je u `SendWindow`. Sledeće je spajanje
sa redom poruka i WinSock petljom pošiljaoca. Pošiljalac sme da pošalje više
segmenata unutar prozora pre prve potvrde. Za svaki beleži ACK, vreme
poslednjeg slanja i broj pokušaja. Ponovo šalje nepotvrđeni segment po
isteku roka. Uspeh zahteva sve potvrde. Prekoračenje broja pokušaja ili
ukupnog roka završava prenos greškom.

**Prijemni prozor** čuva i segmente pristigle van redosleda. Čim postoji
neprekinut niz, primalac ga redom prepisuje u bafer za sastavljanje
poruke. Duplikat dobija novu potvrdu bez ponovnog upisa. Primalac
privremeno pamti završene prenose da ponovljeni poslednji segment ne bi
izazvao novu isporuku.

**Provera** pokriva pomeranje oba kružna prozora, propušten ACK, izgubljen
segment, obrnut redosled, dupliranje, istek rokova i tačno jednu isporuku.
Uporediti primljeni sadržaj sa originalom bajt po bajt.

## 4. Gašenje, merenja i predaja

Zaustaviti prijem novih zahteva. Aktivne prenose završiti ili kontrolisano
prekinuti. Probuditi niti i sačekati da same završe, zatim zatvoriti
sokete i ostale resurse i osloboditi memoriju. Proveriti gašenje kada je
red prazan, kada je pun i kada se čeka ACK.

[Plan testiranja](testiranje.md) obuhvata merenje propusnosti, proveru
curenja resursa, sadržaj izveštaja i pripremu arhive.
