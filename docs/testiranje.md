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

### Automatska proba na Windowsu

[ClumsyProbe.py](../tests/windows/ClumsyProbe.py) koristi Python 3.9+
i već izgrađene Debug programe. [GitHub Actions](../.github/workflows/clumsy.yml)
raspakuje Clumsy 0.3 x64 u `build/clumsy/` posle provere SHA-256.
Na lokalnom računaru koristi isto izdanje i strukturu direktorijuma,
pokreni administratorski terminal i oslobodi UDP port 19000. Skripta
sama pokreće i zaustavlja svoj primerak Clumsyja. Ne pokreći istovremeno
ručni filter ili drugu probu na tom portu.

```powershell
python tests/windows/ClumsyProbe.py baseline
python tests/windows/ClumsyProbe.py effects
python tests/windows/ClumsyProbe.py file
foreach ($rate in 5,20) {
    foreach ($trial in 1..3) {
        python tests/windows/ClumsyProbe.py "$rate-$trial"
    }
}
```

Pre merenja odvojena kontrola šalje 400 numerisanih UDP datagrama kroz
isti filter. Očekivana promena mora se videti u kontroli. Njen broj
odbačenih paketa odnosi se samo na kontrolni niz. Režim `baseline`
pokreće tri prenosa bez filtera. Režim `effects` odvojeno proverava
duplikate, redosled i gubitak ACK-a za poruke sa jednim segmentom.
Režim `file` pokreće dva procesa pri 20% gubitka DATA i upoređuje
primljeni fajl sa originalom ako je isporučen.

Komande iznad koriste rok iz lokalne izgradnje, podrazumevano 250 ms.
Radni tok za Clumsy na grani `izvestaj-posiljalac` pri promeni skripte
ili samog toka postavlja 50 ms samo u privremenoj kopiji za merenje.
Pri ručnom pokretanju toka može se izabrati 250 ili 50 ms.
[Rezultati i logovi](rezultati/clumsy/README.md) razdvojeni su po roku.

Logovi se dopisuju u `build/clumsy-results/results.jsonl`. Sačuvaj
datoteku posle svake serije. Za ocenu prenosa gledaj i izlazni kod
pošiljaoca ili polje `failed` u ispisu programa. Očekivani neuspeh
prenosa pri gubitku može dati uspešno završenu proveru.

### Ručno podešavanje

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

### Provera izlaznog fajla pri 20% gubitka

U [lokalnoj probi preko UDP posrednika](rezultati/README.md#kontrolisani-gubitak-data-datagrama)
prenos 10 MiB dostigao je rok od 120 s. Za ponavljanje u Clumsyju
koristi dva procesa. Alat `udp_batch` iz odeljka 5 proverava bajtove u
memoriji, pa se broj sačuvanih fajlova proverava zasebno.

1. Pripremi ulazni fajl kao u odeljku 2. U terminalu A pokreni
   `receiver.exe` sa novim praznim izlaznim direktorijumom, prozorom 8
   i portom 9000. Zadrži promenljivu `$out` iz tog odeljka.
2. U Clumsyju izaberi samo **Drop 20%** uz filter
   `outbound and loopback and udp and udp.DstPort == 9000`.
   U terminalu B pokreni samo slanje fajla iz odeljka 2, bez teksta.
   Sačuvaj ispis i odmah zabeleži `$LASTEXITCODE`.
3. Posle završetka pošiljaoca zaustavi Clumsy i zatvori primaoca sa
   **Ctrl+C**. U terminalu A zabeleži `$LASTEXITCODE` i broj fajlova
   u `$out`. Ako postoji jedan fajl, uporedi njegov SHA-256 sa ulazom.
4. U izveštaju odvojeno navedi ishod pošiljaoca i isporuku. Za uspeh
   očekuj kod 0 i tačno jedan identičan fajl. Ako istekne rok, sačuvaj
   poruku o grešci i stvarni broj fajlova. Sam izlazni kod pošiljaoca
   ne dokazuje koliko je poruka primalac predao aplikaciji.

## 5. Dva stres testa i merenje resursa

Konačne scenarije dogovorite sa asistentima. Za početak koristite kombinacije iz tabele.
U [nacrtu izveštaja](IKP25-izvestaj-nacrt.docx) su opis obe strane,
simulacije i lokalna merenja na Windowsu. Pri dopuni razdvojite podatke dobijene
preko lokalnog UDP posrednika, pomoću Clumsyja i na LAN-u.

| Test | Menjati | Držati isto |
| --- | --- | --- |
| Prenos tereta veličine 10 MiB | Drop 0%, 5% i 20% na DATA | 10.485.760 B, prozor 8, isti računar i filter |
| Veličina prozora | 1, 2, 4, 8, 16, 32, 64 | Isti teret i mrežni uslovi, izabrani unapred |

Za prvi test ručno namesti Clumsy. Za 0% pritisni **Stop**. Ako si
prethodno testirao izlazni fajl na portu 9000, vrati DATA filter na
`outbound and loopback and udp and udp.DstPort == 19000` za `udp_batch`.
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
        "drop_pct=$drop port=19000 window=$w trial=$trial" | Out-File "$log.meta"
        .\build\windows\Debug\udp_batch.exe --port 19000 --count 1 --bytes 10485760 --window $w 2>&1 |
            Tee-Object -FilePath $log
        $code = $LASTEXITCODE
        "exit_code=$code" | Out-File -FilePath "$log.meta" -Append
        if ($code -eq 130) { throw "Prekid serije" }
    }
}
```

Uz logove i izlazne kodove sačuvaj okruženje, stvarno primenjeni filter
i podešavanje Clumsyja. Za svaku kombinaciju upiši broj uspešnih prenosa
od ukupno tri, medijanu `goodput_MiB_s` uspešnih proba i zbir
`retransmissions` iz svih proba. Ako nijedna nije uspela, napiši
„0/3” i „nema uspešnih prenosa” umesto medijane. Za svaku neuspešnu
probu zadrži `elapsed_s`, broj isporuka, izlazni kod i grešku ako je ima.
Sam kod 1 ne otkriva da li je istekao rok. Za tu proveru koristi i
ispis `sender.exe` iz probe sa odvojenim procesima.

Osnovne probe koriste rok za ACK od 250 ms. Poređenje na LAN-u
vodi odvojeno od osnovne serije
i zabeleži konfiguraciju korišćenu za izgradnju oba programa.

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

### Automatske serije na Windowsu

Posle izgradnje iz odeljka 1, za Windows sa engleskim nazivima brojača
pokreni sledeću komandu u PowerShell-u. Pre pokretanja zatvori ostale
instance programa `udp_batch.exe` da brojači prate pravi PID.

```powershell
.\tests\windows\Measure-Receiver.ps1
```

Skripta pokreće tri zasebna procesa, svaki sa 10.000 poruka po 64 B.
U `build/receiver-<vreme>/trial-<broj>/` upisuje izlaz programa,
greške i CSV sa brojačima. Za poređenje koristi isti PID pre i posle
serije. Uzorkovanje u sredini serije je približno jer skripta vreme
meri od pokretanja procesa. Brojač promena konteksta obuhvata ceo sistem.
Broj otvorenih handle-ova poredi dok primalac i soket još rade u obe pauze.

Ako su `gflags.exe` i `umdh.exe` dostupni u putanji, u administratorskom
PowerShell-u možeš automatizovati i poređenje hipa. Ako je praćenje već
bilo uključeno, pokreni samo skriptu sa `-Heap` i zadrži prethodno stanje.

```powershell
gflags.exe /i udp_batch.exe +ust
if ($LASTEXITCODE) { throw "Praćenje nije uključeno" }
try { .\tests\windows\Measure-Receiver.ps1 -Heap }
finally { gflags.exe /i udp_batch.exe -ust }
```

Za svaki PID nastaju `before.txt`, `after.txt` i `diff.txt`. Uporedi
iste stekove alokacija kroz sve tri serije. Rezultate serija sa uključenim
praćenjem hipa vodi odvojeno od merenja propusnosti.

### Ručno poređenje snimaka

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
$batchPid = 1234 # zameni ispisanim PID-om
$run = New-Item -ItemType Directory -Force -Path ("build/logovi/umdh-$batchPid-" + (Get-Date -Format yyyyMMdd-HHmmss-fff))
$before = Join-Path $run.FullName 'heap-before.txt'
$after = Join-Path $run.FullName 'heap-after.txt'
umdh "-p:$batchPid" "-f:$before"
if ($LASTEXITCODE -ne 0) { throw "Prvi UMDH snimak nije uspeo" }
# Sačekaj poruku snapshot=after u prvom terminalu.
umdh "-p:$batchPid" "-f:$after"
if ($LASTEXITCODE -ne 0) { throw "Drugi UMDH snimak nije uspeo" }
umdh $before $after | Out-File -Encoding utf8 (Join-Path $run.FullName 'heap-diff.txt')
if ($LASTEXITCODE -ne 0) { throw "UMDH poređenje nije uspelo" }
```

Sačuvaj razliku, zabeleži alokacije koje rastu i ponovi snimanje da
razlikuješ jednokratnu inicijalizaciju od rasta pri svakom prenosu.
U PerfMon-u za isti PID sačuvaj broj handle-ova i niti pre prenosa,
tokom prenosa i u drugoj pauzi. UMDH poredi alokacije memorije.
Rast broja handle-ova sa 83 na 87 iz ranijeg PowerShell uzorkovanja
treba proveriti odvojeno u PerfMon-u.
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

- Iz `build/logovi/` prenesi u `docs/rezultati/` pregledane logove
  i sažetke merenja, uključujući neuspele probe. Ukloni privatne putanje
  i podatke o računaru koji nisu potrebni za ponavljanje merenja.
  U izveštaju navedi relativne putanje do priloga.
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
