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
