# Testiranje i predaja

Komande se pokreću iz korena repozitorijuma. Preduslovi za izgradnju
su u [README-u](../README.md). Za mrežne probe koristi PowerShell na Windowsu.

## Simulacija bez soketa

Na macOS-u i Linuxu pokreni sledeće komande.

```sh
cmake --preset portable
cmake --build --preset portable
ctest --preset portable
./build/portable/protocol_integration_tests --stress
```

Među šest testova je `protocol_integration`. On kopira DATA iz predajnog
prozora i vraća mu ACK koji generiše prijemni prozor. U prvoj probi gubi
segment 0, menja bajt segmenta 1 posle računanja CRC-a i dvaput prosleđuje
segment 2. Po isteku roka očekuje samo segmente 0 i 1. U drugoj probi
odbacuje završni ACK i proverava da ponovljeni DATA dobija ACK bez druge
isporuke. Slede prekid posle poslednjeg pokušaja, novi prenos prazne
poruke i 10.000 zasebnih prenosa sa proverom sadržaja.

Dodatna opcija `--stress` pokreće 11 proba sa 10 MiB. Bez gubitaka
svih sedam veličina prozora treba da prenese sadržaj bajt po bajt.
Sa prozorom 8 simulacija odbacuje svaki 20. ili svaki 5. DATA, računajući
i ponavljanja. Uz čekanje ACK od 250 ms oba prenosa dostižu ukupni rok
od 120 s bez isporuke. Sa 50 ms oba treba da se završe jednom isporukom.
Izlaz 0 znači da se svaki ishod poklopio sa očekivanim, uključujući
dva slučaja `transferTimeout`.

Polje `simulated_ms` broji samo čekanje na potvrde. Obrada paketa i
mrežni put u modelu traju nula milisekundi. Za izbor prozora i roka
koristi merenja preko UDP-a iz odeljaka 4 i 5.

## 1. Izgradi i pokreni automatske provere

```powershell
cmake --preset windows
cmake --build --preset windows
ctest --preset windows
```

Očekuje se 13 prolaznih testova. Za zasebnu simulaciju na Windowsu pokreni
`.\build\windows\Debug\protocol_integration_tests.exe --stress`.
`receiver_loopback` šalje i oštećeni
datagram da proveri CRC. `send_window` simulira izgubljeni ACK i proverava
koji segment se ponavlja. `receive_window` proverava redosled segmenata i
ponovljeni završni segment, a `sender_loopback` pokreće pravi
`sender.exe` i poredi primljene bajtove.

## 2. Ručno proveri oba programa

U terminalu A napravi nov izlazni direktorijum i pokreni primaoca.

```powershell
$out = New-Item -ItemType Directory -Path ("build/primljeno-" + (Get-Date -Format yyyyMMdd-HHmmss-fff))
.\build\windows\Debug\receiver.exe --port 9000 --window 8 --out $out.FullName
```

U terminalu B pošalji tekst i reproducibilan binarni fajl od 10 MiB.

```powershell
$inputFile = Join-Path (Get-Location) 'build\test-10MiB.bin'
$bytes = [byte[]]::new(10MB)
[Random]::new(25).NextBytes($bytes)
[IO.File]::WriteAllBytes($inputFile, $bytes)
.\build\windows\Debug\sender.exe --port 9000 --window 8 --text "Ćao, svijete!"
$LASTEXITCODE
.\build\windows\Debug\sender.exe --port 9000 --window 8 --file $inputFile
$LASTEXITCODE
```

Obe komande treba da prijave potvrđen prenos i vrate 0. U terminalu A
pritisni **Ctrl+C**. Kada se vrati PowerShell prompt, proveri da su
primljene tačno dve poruke. Fajlovi se numerišu prema redosledu prijema.

```powershell
$files = @(Get-ChildItem -LiteralPath $out.FullName -File | Sort-Object Name)
$files.Count -eq 2
[IO.File]::ReadAllText($files[0].FullName, [Text.Encoding]::UTF8) -ceq "Ćao, svijete!"
$inputFile = Join-Path (Get-Location) 'build\test-10MiB.bin'
(Get-FileHash -LiteralPath $inputFile).Hash -eq (Get-FileHash -LiteralPath $files[1].FullName).Hash
Get-Process sender,receiver -ErrorAction SilentlyContinue
```

Sve tri provere treba da vrate `True`. Ako ste pokrenuli samo ova dva
procesa, poslednja komanda treba da vrati prazan rezultat. Za prikaz
teksta uživo možeš pokrenuti primaoca bez `--out` i ponoviti `--text`.

## 3. Proveri 10 i 10.000 zahteva

Dovoljan je jedan terminal. `udp_batch.exe` pokreće pravog primaoca na
lokalnom Windows UDP soketu i ponovo koristi predajni soket i istu
funkciju za slanje kroz celu seriju. Svaka sintetička poruka ima redni
broj i proverava se bajt po bajt.

```powershell
New-Item -ItemType Directory -Force .\build\logovi | Out-Null
.\build\windows\Debug\udp_batch.exe --count 10 --bytes 64
.\build\windows\Debug\udp_batch.exe --count 10000 --bytes 64 | Tee-Object .\build\logovi\serija-10000.txt
$LASTEXITCODE
```

Za veliku seriju očekuj `successful=10000`, `failed=0`, `duplicates=0`,
`invalid=0`, `receiver_error=0` i izlaz 0. `acknowledged` broji
potvrđene prenose, `delivered` ispravne jedinstvene isporuke, a
`successful` zahtjeve koji su ispunili oba uslova. Duplikat je druga
isporuka poruke aplikaciji. `retransmissions` posebno broji stvarno
poslata ponavljanja DATA segmenata. `goodput_MiB_s` računa ispravne
potvrđene bajtove po sekundi, bez vremena izgradnje procesa i pauza za
snimke memorije.

## 4. Clumsy na testnom UDP portu

1. Preuzmi Windows x64 izdanje, raspakuj ga i pokreni s administratorskim
   pravima. Običan build i `udp_batch.exe` pokreću se iz već otvorenog
   terminala. [Zvanični Clumsy priručnik](https://jagt.github.io/clumsy/manual)
2. U **Filtering** stavi `outbound and loopback and udp and udp.DstPort == 19000`
   za DATA. Za probu s izgubljenim ACK-ovima zamijeni
   `udp.DstPort` sa `udp.SrcPort`. Za loopback koristi **Outbound**.
   Zapiši filter i zadati procenat kao podešavanje alata. Ponašanje
   presretanja na loopbacku može uticati na stvarni procenat gubitka.
   [Ograničenja loopback testiranja](https://jagt.github.io/clumsy/manual)
3. Aktiviraj samo jedan efekat i pritisni **Start**. Prvo probaj
   **Drop** 5%, zatim **Duplicate** 10%, zatim **Out of order** 10%.
   Posle svake promene filtera zaustavi i ponovo pokreni presretanje.
   Za efekte na DATA koristi višesegmentne poruke.
4. Iz terminala pokreni sledeću komandu za svaki scenario. Sačuvaj
   ispis pod novim imenom za svaki efekat.

```powershell
.\build\windows\Debug\udp_batch.exe --port 19000 --count 20 --bytes 8192 --window 8
$LASTEXITCODE
```

5. Za ACK-only filter probaj **Drop** 10% i 20 kratkih poruka sa
   `--bytes 64`. Kod takvih poruka svaki ACK je završni. Ako ima
   ponavljanja, proveri da je `duplicates=0`. Gubitak je nasumičan.
   `send_window` i `receive_window` su dodatne ponovljive provere.
6. Završi svaki scenario klikom na **Stop**. Zabeleži ponavljanja,
   isporuke, greške i izlazne kodove, uključujući neuspjele prenose.

## 5. Dva stres testa i merenje resursa

Konačne scenarije dogovorite sa asistentima. Za početak koristite kombinacije iz tabele.
U [nacrtu izveštaja](IKP25-izvestaj-nacrt.docx) su rezultati simulacije
i zasebna tabela za merenja preko UDP-a na Windowsu.

| Test | Menjati | Držati isto |
| --- | --- | --- |
| Prenos tereta veličine 10 MiB | Drop 0%, 5% i 20% na DATA | 10.485.760 B, prozor 8, isti računar i filter |
| Veličina prozora | 1, 2, 4, 8, 16, 32, 64 | Isti teret i mrežni uslovi, izabrani unapred |

Za prvi test ručno namesti Clumsy. Za 0% pritisni **Stop**.
Svaku kombinaciju ponovi bar tri puta, npr. `--count 3` daje tri
prenosa u seriji i zbirnu propusnost. Za medijanu pojedinačnih prenosa
koristi `--count 1` i pokreni tri odvojene serije.

```powershell
# Pokreni blok tri puta. Pre svakog pokretanja podesi Clumsy i upiši 0, 5 ili 20.
# Promenljiva $drop samo označava uslove merenja.
$drop = 0
$windows = if ($drop -eq 0) { 1,2,4,8,16,32,64 } else { 8 }
$dir = New-Item -ItemType Directory -Path ("build/logovi/drop-$drop-" + (Get-Date -Format yyyyMMdd-HHmmss-fff)) -Force
git rev-parse HEAD | Set-Content (Join-Path $dir.FullName 'commit.txt')
foreach ($w in $windows) {
    foreach ($trial in 1..3) {
        $log = Join-Path $dir.FullName "w$w-proba$trial.txt"
        .\build\windows\Debug\udp_batch.exe --port 19000 --count 1 --bytes 10485760 --window $w 2>&1 |
            Tee-Object -FilePath $log
        $code = $LASTEXITCODE
        "exit_code=$code" | Out-File -FilePath $log -Append
        if ($code -eq 130) { throw "Prekid serije" }
    }
}
```

Za svaki rezultat zapiši verziju koda (SHA commita), okruženje, prozor,
filter i podešeni gubitak, propusnost, korisne bajtove, ponovna slanja i
neuspjele prenose. Poredi medijane pod istim uslovima. Sačuvaj i
neuspjele probe. Brz prozor s više izgubljenih prenosa treba ocijeniti
zajedno s njegovom uspješnošću.

1. Otvori `perfmon.exe` i pripremi **Data Collector Set** ili dodaj
   brojače u **Performance Monitor**. Uzorkuj, na primjer, svake sekunde.
2. Za `udp_batch` prati **Process → % Processor Time, Private Bytes,
   Handle Count, Thread Count**. Za odvojene aplikacije biraj instance
   `sender` i `receiver`. `--pause-seconds 15` ostavlja vrijeme da
   izabereš proces prije mjerenja.
3. Zabeleži **System → Context Switches/sec** i **Network Interface →
   Bytes Total/sec** za adapter kojim ide LAN proba. Loopback ne
   prolazi kroz fizički adapter. Za mrežno opterećenje na adapteru
   ponovi probu između dva računara s `receiver.exe --lan` i
   `sender.exe --host <IPv4-primaoca>`. Uz mrežnu propusnost zasebno
   zabeleži korisnu propusnost koju računa aplikacijski test.
4. Pokreni snimanje pre prenosa, zaustavi posle prenosa i sačuvaj log.
   Pri kratkim prenosima ponovi istu seriju duže da dobiješ više uzoraka.

## 6. Memorija, handle-ovi i završetak

Za UMDH koristi **Debugging Tools for Windows** iz Windows SDK-a.
Pokreni sledeće komande kao administrator iz terminala u kojem su
dostupni `gflags.exe` i `umdh.exe`. Postavi praćenje pre pokretanja
procesa. [Microsoftov vodič za UMDH](https://learn.microsoft.com/en-us/windows-hardware/drivers/debugger/using-umdh-to-find-a-user-mode-memory-leak)

```powershell
gflags /i udp_batch.exe +ust
$env:_NT_SYMBOL_PATH = (Resolve-Path .\build\windows\Debug).Path
$env:OANOCACHE = '1'
.\build\windows\Debug\udp_batch.exe --count 10000 --bytes 64 --pause-seconds 60
```

U drugom administratorskom terminalu iz istog direktorijuma postavi
putanju do simbola i prepiši PID koji alat ispiše. Koristi isti PID za oba snimka. Prvu komandu `umdh`
pokreni u pauzi `snapshot=before`, drugu u pauzi `snapshot=after`.
Ako promašiš pauzu, ponovi seriju sa dužom pauzom.

```powershell
$env:_NT_SYMBOL_PATH = (Resolve-Path .\build\windows\Debug).Path
$batchPid = 1234 # zamijeni ispisanim PID-om
umdh "-p:$batchPid" "-f:build\logovi\heap-before.txt"
# Sačekaj poruku snapshot=after u prvom terminalu.
umdh "-p:$batchPid" "-f:build\logovi\heap-after.txt"
umdh build\logovi\heap-before.txt build\logovi\heap-after.txt |
  Out-File -Encoding utf8 build\logovi\heap-diff.txt
```

Sačuvaj razliku, zabeleži alokacije koje rastu i ponovi snimanje da
razlikuješ jednokratnu inicijalizaciju od rasta pri svakom prenosu.
U PerfMon-u uporedi broj handle-ova i niti prije i poslije serije.
Po isteku druge pauze alat zatvara primaoca i soket, pa ispisuje
rezultat. Kad su svi snimci gotovi, ukloni privremeno praćenje.

```powershell
gflags /i udp_batch.exe -ust
```

Za probu prekida **dok pošiljalac čeka ACK**, uključi ACK-only filter
za port 9000 s **Drop 100%**, pokreni primaoca i pošalji fajl.
Odmah pritisni **Ctrl+C** u prozoru pošiljaoca. Očekuj kod 130.
Zatim pritisni **Stop** u Clumsyju i **Ctrl+C** kod primaoca. Po
povratku oba prompta potvrdi da su procesi završeni. Za prekid samog
benchmarka koristi **Ctrl+C** u njegovom terminalu.

## Završna predaja

- Pripremiti PDF, DOCX ili PPT sa poglavljima **Uvod**, **Dizajn**
  (dijagram i obrazloženje), **Strukture podataka**, **Rezultati testiranja**,
  **Zaključak** i **Potencijalna unapređenja**.
- Pre pakovanja pokrenuti Clean u Visual Studiju. Iz kopije za predaju
  izostaviti generisani `build/`, `.vs/`, `Debug/`, `Release/`, `x64/`,
  `*.sdf` i `*.VC.db`. Proveriti da se projekat iz arhive gradi od nule.
- Pripremiti 7z, ZIP ili RAR pod imenom
  `IKP – <brojevi indeksa>, <imena i prezimena>, 25`.
  Arhiva se šalje preko Google forme pre januarske odbrane u terminu
  dogovorenom sa asistentima.
