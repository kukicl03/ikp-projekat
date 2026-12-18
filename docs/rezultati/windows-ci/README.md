# Prijem 30.000 poruka na Windowsu

Na [Windows Server 2022 u GitHub Actions](https://github.com/kukicl03/ikp-projekat/actions/runs/50393002499/job/155475614334)
18. decembra 2026. završen je korak `Sample Windows performance counters`.
Grana je bila na reviziji `f41a88b`, a CI je testirao privremeni spoj `b3f6434`.
Svaka proba je pokrenula nov proces `udp_batch.exe` u konfiguraciji x64 Debug
sa 10.000 poruka po 64 B, prozorom 8 i pauzama od pet sekundi. Slanje i
prijem koristili su lokalni UDP. Clumsy je bio isključen.

| PID | Potvrđene i isporučene | Handle-ovi pre → posle | Niti pre → posle | Privatna memorija pre → posle (B) |
| ---: | ---: | ---: | ---: | ---: |
| 4848 | 10.000 | 88 → 92 | 5 → 5 | 1.798.144 → 1.896.448 |
| 1268 | 10.000 | 82 → 86 | 5 → 5 | 1.748.992 → 1.847.296 |
| 8012 | 10.000 | 82 → 86 | 4 → 4 | 1.712.128 → 1.810.432 |

[Ispisi programa](serije.txt) potvrđuju po jednu isporuku svih poruka
bez duplikata, neispravnog sadržaja ili ponavljanja. [CSV brojača](brojaci.csv)
objedinjuje tri loga iz PowerShell komande `Get-Counter`. Za svaki PID
upoređeni su prvi uzorak u početnoj pauzi i prvi uzorak nakon signala
`snapshot=after`, dok su nit i soket još aktivni. Oznaka faze prethodi
čitanju brojača, pa prelazni uzorak može zahvatiti dve faze.
Brojač promena konteksta odnosi se na ceo sistem.

U svakoj seriji porast je bio četiri handle-a i 96 KiB privatne memorije.
Broj niti je ostao isti. Svaka serija koristi novi proces, pa iz ovoga
ne možemo zaključiti da se razlika nagomilava u jednom procesu.

Zaseban korak UMDH za PID 1928 u istom pokretanju nije uspeo da prikupi
stekove alokacija. Zbog tog koraka čitav posao nosi oznaku neuspeha.
Taj pokušaj izuzet je iz tabele. Prijavljeno upozorenje odgovara
[poznatoj grešci UMDH iz Windows 11 SDK-a](https://learn.microsoft.com/en-us/troubleshoot/windows/win32/umdh-windows-11-sdk-not-work-fine).

## UMDH poređenje posle 10.000 zahteva

[Drugo pokretanje na Windows Serveru 2022](https://github.com/kukicl03/ikp-projekat/actions/runs/50393352422/job/155476828987)
koristilo je Debugging Tools iz Windows 10 SDK-a (grana `cb49db1`, CI spoj `0289735`).
Za svaku probu upoređeni su snimci istog PID-a tokom pauza od 10 s, dok su
prijemna nit i soket radili. Svaka od tri dodatne serije imala je 10.000
uspešnih zahteva po 64 B, bez duplikata ili neispravnih poruka.

| PID | Snimci i logovi | Razlika traženih bajtova | Dodatni trošak (B) | Ukupna razlika (B) |
| ---: | --- | ---: | ---: | ---: |
| 5064 | [Serija 1](umdh-1/) | +1.768 | +184 | +1.952 |
| 3752 | [Serija 2](umdh-2/) | +1.768 | +200 | +1.968 |
| 7128 | [Serija 3](umdh-3/) | +1.780 | +236 | +2.016 |

Kolone su decimalne vrednosti heksadecimalnih brojeva iz reda
`Total increase` u svakom `diff.txt`. U sva tri poređenja pozitivne
razlike imaju stekove koji uključuju `BCryptGenRandom`. Pošiljalac
poziva tu funkciju u `sender/Transfer.cpp` pri izboru identifikatora
prenosa. To ne utvrđuje uzrok promene broja handle-ova. Snimci su
uzeti pre gašenja procesa. Za razdvajanje jednokratne inicijalizacije
od trajnog rasta treba uporediti uzastopne serije u istom zagrejanom procesu.

Svaki direktorijum sadrži snimke `before.txt` i `after.txt`, njihovu
razliku, ispis procesa i CSV brojača. Naziv virtuelnog računara zamenjen
je oznakom `windows-runner`, a završeci redova i završne praznine su
ujednačeni. UMDH prati hip, dok privatna memorija obuhvata i druge
alokacije. Razlike iz ovih proba ne treba sabirati sa prethodnom tabelom.
