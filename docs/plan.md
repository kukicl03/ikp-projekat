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

Dogovoriti binarni zapis paketa sa tipom, identifikatorom prenosa,
rednim brojem segmenta, dužinom podataka, podacima za sastavljanje
poruke i CRC-om. ACK identifikuje konkretan prenos i segment.
Obe strane treba da koriste isti kod za zapis i čitanje polja.

**Provera** pokriva poslednji kraći segment, skraćen datagram, netačnu
dužinu, izmenjen bajt i ACK za pogrešan prenos. Neispravan segment se
odbacuje bez potvrde.

## 2. Redovi i niti

| Aplikacija | Glavna nit | Protokolska nit |
| --- | --- | --- |
| Pošiljalac | Čita poruku ili fajl i stavlja zahtev u kružni red za slanje. | Preuzima zahtev, deli ga na segmente, šalje ih i prati ACK i rokove. |
| Primalac | Iz kružnog reda završenih poruka preuzima celu poruku i prikazuje je ili čuva kao fajl. | Prima datagrame, proverava format i CRC, potvrđuje segmente i sastavlja poruku. |

Svaki red štiti kritična sekcija. Jedan semafor broji dostupne stavke,
drugi slobodna mesta. Za pun red ili iscrpljen pool definisati ograničeno
čekanje ili odbijanje zahteva. Odrediti maksimalnu veličinu poruke
tako da planirani test sa fajlom od 10 MB može da se izvrši.

**Provera** za svaki red pokriva prazan i pun red, prelazak preko kraja
niza, redosled poruka i buđenje niti pri gašenju.

## 3. Klizajući prozori

Svaka protokolska nit upravlja svojim prozorom i sopstvenim pool-om.
Za svaki segment pozajmljuje blok iz pool-a i po završetku ga vraća.
Neblokirajući soket i `select` sa vremenskim ograničenjem omogućavaju
redovnu proveru rokova i zahteva za gašenje.

**Predajni prozor** je kružni niz zapisa. Pošiljalac sme da pošalje više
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
