# Lokalni rezultati testiranja

Mereno 17. decembra 2026. na Windowsu (build 26300, Intel Core i5-11300H, 4 jezgra i 8 logičkih procesora), x64 Debug, kod `cb6d4ed`. Oba kraja koristila su IPv4 loopback. CTest je prethodno prošao 12/12, uključujući 10.000 zahteva od 64 B.

## Veličina predajnog i prijemnog prozora

Za svaku veličinu pokrenute su tri odvojene serije od po jednog prenosa. Svaki prenos imao je 10.485.760 B, segmente od 1.024 B i isti prozor na oba kraja. Alat je proverio sadržaj bajt po bajt. Primenjen je podrazumevani rok od 120 s, bez namerno uvedenog gubitka. [Sirovi rezultati](localhost-prozori.csv)

| Prozor | Uspešni prenosi | Minimum (MiB/s) | Medijana (MiB/s) | Maksimum (MiB/s) | Ponovna slanja ukupno |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 3/3 | 5,251 | 6,368 | 6,438 | 0 |
| 2 | 3/3 | 10,544 | 11,226 | 11,420 | 0 |
| 4 | 3/3 | 12,324 | 12,495 | 13,467 | 0 |
| 8 | 3/3 | 12,601 | 13,020 | 13,403 | 0 |
| 16 | 3/3 | 7,583 | 13,340 | 13,648 | 0 |
| 32 | 3/3 | 10,956 | 13,164 | 13,808 | 0 |
| 64 | 3/3 | 3,772 | 10,226 | 10,365 | 9 |

Prozor 16 imao je najveću medijanu, oko 2,5% veću od prozora 8, uz slabiji minimum. Prozor 8 ostaje predlog za početno podešavanje do ponovljenog merenja na LAN-u. Svih 21 prenos je potvrđen i isporučen tačno jednom, bez razlike u sadržaju.

Jedno ponavljanje sa prozorom 8 možeš pokrenuti ovom komandom.

```powershell
.\build\windows\Debug\udp_batch.exe --count 1 --bytes 10485760 --window 8
```

## Resursi tokom lokalnog prenosa

U posebnoj seriji jedan proces `udp_batch.exe` preneo je 12 puta po 10 MiB s prozorom 8. Svih 12 prenosa je prošlo, ukupno 120 MiB za 9,446 s uz 12,704 MiB/s. PowerShell je uzorkovao proces na približno 250 ms, uz četiri sekunde pauze pre i posle. [Izlaz programa](localhost-resursi-izlaz.txt) · [Uzorkovanje](localhost-resursi.csv)

| Mera | Stabilizovani uzorak pre prenosa | Maksimum tokom prenosa | Poslednji uzorak posle prenosa |
| --- | ---: | ---: | ---: |
| Kumulativno CPU vreme | 31 ms | 17.656 ms | 18.125 ms |
| Privatna memorija | 11,77 MiB | 21,89 MiB | 11,86 MiB |
| Radni skup | 16,51 MiB | 26,78 MiB | 16,78 MiB |
| Handle-ovi | 83 | 87 | 87 |
| Niti | 5 | 5 | 5 |

Privatna memorija se posle prenosa vratila približno na početnu vrednost. Razlika od četiri handle-a je opažanje za jedan proces i jednu seriju. Za zaključak o curenju potrebni su ponovljeno uzorkovanje i UMDH snimci za isti PID.

U drugoj seriji s istim obimom posla, sistemski brojač promene konteksta u proseku je pokazao 14.525/s pre prenosa, 15.527/s tokom prenosa i 12.460/s posle prenosa. To je brojač celog sistema i uključuje pozadinske procese. Mrežno opterećenje fizičkog adaptera treba meriti na LAN-u. [Uzorkovanje sistemskog brojača](localhost-kontekst.csv)

## Kontrolisani gubitak DATA datagrama

Na istom računaru pokrenuti su odvojeni `sender.exe` i `receiver.exe`. Lokalni UDP posrednik odbacivao je DATA datagrame, uključujući ponovljena slanja, s podešenom verovatnoćom od 0%, 5% ili 20%. ACK je prosleđivan. Prozor je bio 8 na oba kraja. Posrednik je beležio stvarni broj odbačenih paketa i ponovljenih DATA segmenata. Vreme ovde uključuje pokretanje pošiljaoca i čitanje fajla.

| Teret | Podešeni gubitak | Uspešni prenosi | Medijana vremena (s) | Ponovna slanja ukupno |
| --- | ---: | ---: | ---: | ---: |
| 256 KiB | 0% | 3/3 | 0,052 | 0 |
| 256 KiB | 5% | 3/3 | 2,513 | 50 |
| 256 KiB | 20% | 3/3 | 8,272 | 212 |

Svih devet malih prenosa dalo je tačno jedan fajl identičan originalu. [Sirovi rezultati](localhost-kontrolisani-gubitak.csv)

Za 10 MiB urađena je po jedna proba sa istim ulazom i semenom generatora 25.

| Podešeni gubitak | Izmereni gubitak | Vreme (s) | Ponovna slanja | Ishod |
| ---: | ---: | ---: | ---: | --- |
| 0% | 0,000% | 0,900 | 0 | Jedan fajl identičan originalu |
| 5% | 5,036% | 102,316 | 543 | Jedan fajl identičan originalu |
| 20% | 19,578% | 120,036 | 991 | Istek ukupnog roka. Pošiljalac vratio 1, primalac sačuvao 0 fajlova. |

Pri većem gubitku protokol je kontrolisano završio po isteku podešenog roka od 120 s. Za konačan rezultat ponoviti isti scenario u Clumsyju i sačuvati i neuspešne probe.

## Duplikati, izgubljena završna potvrda i gašenje

U odvojenoj proveri posrednik je namerno promenio redosled segmenata, duplirao jedan DATA, poslao oštećenu kopiju i odbacio prvi ACK za segment s najvećim rednim brojem. Pošiljalac je završio uspešno, taj ACK je stigao ponovo, a primalac je sačuvao tačno jedan identičan fajl od 3.074 B. Primalac je na Ctrl+Break završio sa kodom 0. Zaseban pokušaj prekida pošiljaoca dok čeka ACK završio je kodom 130.

## Simulacija u memoriji na macOS-u

Dana 18. decembra 2026. iz čiste arhive sa izvornim kodom revizije
`05199fe` pokrenuti su CMake i CTest sa postavkom `portable` na macOS-u
(ARM64, AppleClang 21). Prošlo je svih šest testova.
[Ispis dodatnih 11 proba](simulacija-10MiB.txt) dobijen je komandom
`./build/portable/protocol_integration_tests --stress`.

Bez gubitaka svih sedam prozora prenelo je po 10 MiB. Sa prozorom 8
simulacija odbacuje svaki 20. ili svaki 5. DATA datagram, uključujući
ponavljanja. Uz rok za ACK od 250 ms oba prenosa dostigla su ukupni
rok od 120 s. Sa 50 ms oba su uspela. Polje `simulated_ms` sabira samo
čekanje na potvrde. Raspored gubitaka razlikuje se od nasumičnog
odbacivanja kod lokalnog UDP posrednika. Rok od 50 ms ostaje kandidat
za mrežnu proveru.

## Ponovljena merenja na Windows Serveru 2022

[Tri nove serije sa po 10.000 poruka](windows-ci/README.md) imaju odvojene
logove i brojače. Ne kombinuju se sa prethodnim merenjima na lokalnom
računaru jer su hardver i veličina tereta različiti.

## Clumsy na Windows Serveru 2022

[Rezultati Clumsy proba i izvorni logovi](clumsy/README.md) obuhvataju
prenose 10 MiB, neuspele pokušaje, odvojene procese, dupliranje, promenu
redosleda i izgubljene završne potvrde. Za tumačenje je bitno razlikovati
zadat procenat u alatu od broja gubitaka u kontrolnom nizu.

## Provere pre predaje

- Luka ponavlja merenje prozora na LAN-u i potvrđuje izbor prozora uz uspešnost i raspon propusnosti.
- Obojica potvrđuju konačne stres scenarije sa asistentima i unose ih u dokumentaciju za odbranu. [Postupak za testiranje](../testiranje.md)
