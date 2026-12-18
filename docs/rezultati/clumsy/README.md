# Clumsy na Windows Serveru 2022

Dana 18. decembra 2026. pokrenuli smo
[Clumsy 0.3 x64](https://jagt.github.io/clumsy/download) na Windows
runnerima u GitHub Actions. Svaka proba koristila je lokalni IPv4 UDP
port 19000, prozor 8, segmente od 1.024 B, osam pokušaja po segmentu
i ukupan rok od 120 s. Programi su izgrađeni kao x64 Debug.

## Podrazumevani rok za ACK od 250 ms

[Pokretanje 50403408517](https://github.com/kukicl03/ikp-projekat/actions/runs/50403408517)
koristilo je reviziju `4afd8d9`. [Tabela svih devet proba](serije.csv)
uključuje izlazne kodove, vreme, isporuke i zbirne brojače programa
`udp_batch.exe`. Svaka proba prenosi 10.485.760 B. Medijana obuhvata
uspešne probe, a broj ponovljenih slanja sve tri probe po uslovu.

| Podešeni gubitak DATA | Uspešno | Medijana (MiB/s) | Ponavljanja | Logovi |
| --- | ---: | ---: | ---: | --- |
| 0% | 3/3 | 24,060 | 0 | [Bez filtera](baseline.jsonl) |
| 5% | 0/3 | — | 1.986 | [1](5-1.jsonl) · [2](5-2.jsonl) · [3](5-3.jsonl) |
| 20% | 0/3 | — | 3.246 | [1](20-1.jsonl) · [2](20-2.jsonl) · [3](20-3.jsonl) |

Svih šest neuspešnih pokušaja trajalo je približno 120 s i završilo se
kodom 1 bez isporuke. U [probi sa odvojenim procesima](file.jsonl)
pri 20% gubitka pošiljalac je izričito prijavio istek ukupnog roka
posle 120,079 s. Primalac je posle Ctrl+Break izašao sa kodom 0 i
ostavio prazan izlazni direktorijum. Polje `identical=false` ovde
znači da nije bilo fajla za poređenje.

[Posebne probe](effects.jsonl) koristile su po jedan efekat sa
verovatnoćom 10%. Dupliranje i promena redosleda dala su po 20/20
ispravnih poruka od 8 KiB, sa 0 i 3 ponavljanja. Sa gubitkom ACK-a
svih 100 poruka od 64 B isporučeno je tačno jednom uz 12 ponavljanja.
Svaka poruka je imala jedan segment, pa je svaki ACK bio završni.

## Granice poređenja

Filter je bio `outbound and loopback and udp and udp.DstPort == 19000`
za DATA, odnosno `udp.SrcPort` za ACK. Pre svakog scenarija poseban
niz od 400 numerisanih datagrama proverio je dejstvo filtera.
Brojevi iz polja `control` odnose se samo na taj niz. Zadata stopa
nije merenje stvarnog procenta izgubljenih segmenata tokom prenosa.

Pri 5% kontrole su tri puta zabeležile po 33 odbačena datagrama,
a pri 20% po 90. I brojevi ponavljanja su se poklopili unutar svake
grupe. To ograničava zaključke o različitim slučajnim obrascima gubitaka.
U ranijoj [probi s UDP posrednikom](../README.md) pri 5% fajl je stigao
za 102,316 s. Razlikuju se način uvođenja gubitaka, okruženje i način
merenja vremena. Nijedna od ovih serija ne meri LAN.

## Dodatna proba sa rokom od 50 ms

[Pokretanje 50404005191](https://github.com/kukicl03/ikp-projekat/actions/runs/50404005191)
koristilo je reviziju `f57cdb7`. Rok za ACK promenjen je samo u privremenoj
kopiji izvornog koda tokom izgradnje na runneru. Provera je ponovljena sa
istim filterima i veličinama poruka. U biblioteci je ostalo 250 ms.

U [odvojenoj probi fajla](50ms/file.jsonl) sa gubitkom 20% pošiljalac je
posle 79,609 s prijavio da je iscrpeo dozvoljeni broj pokušaja. Za isti
ulaz i 250 ms istekao je ukupni rok od 120 s. U oba slučaja primalac je
izašao sa kodom 0 i bez sačuvanog fajla. Razlog prekida potvrdio je
`sender.exe`. Zbirni kod 1 iz programa `udp_batch.exe` sam po sebi ne
razlikuje ta dva uzroka.

[Izvorni podaci za 50 ms](50ms/serije.csv) sadrže po tri završene
probe. [Prvi CI pokušaj za 5-1](https://github.com/kukicl03/ikp-projekat/actions/runs/50404005191/job/155513399939)
prekinut je zbog vremenskog ograničenja posla bez izlaza programa.
Za to mesto koristi se ponovljena proba. Neuspešni prenosi sa
raspoloživim logom ostaju u tabeli, uključujući sva tri pri 20%.
[Provere duplikata, promene redosleda i ACK-a](50ms/effects.jsonl)
dale su po 20, 20 i 100 uspešnih isporuka, bez duplikata.

| Podešeni gubitak DATA | Uspešno | Medijana (MiB/s) | Ponavljanja |
| --- | ---: | ---: | ---: |
| 0% | 3/3 | 17,319 | 0 |
| 5% | 3/3 | 0,314 | 2.109 |
| 20% | 0/3 | — | 8.535 |

Kraći rok omogućio je isporuku pri 5% gubitka u ove tri probe.
Pri 20% nijedna postavka nije dala kompletan prenos. Rezultate ne treba
direktno preneti na LAN, gde kašnjenje potvrda može da poveća broj
nepotrebnih ponavljanja. Čak se i propusnost bez gubitaka razlikovala
između grupa virtuelnih računara.
