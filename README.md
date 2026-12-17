# IKP 25 · Pouzdan prenos preko UDP-a

Tim 25 · Industrijski komunikacioni protokoli · 2026/27.

Primalac čita DATA datagrame, proverava CRC, šalje ACK i sastavlja
poruke i kada segmenti stignu van redosleda. Gotovu poruku ispisuje ili
čuva kao fajl. Pošiljalac učitava tekst ili fajl i koristi predajni
prozor za slanje i ponavljanje nepotvrđenih segmenata.

## Pokretanje na Windowsu

Potrebni su Visual Studio 2022 sa paketom **Desktop development with C++**,
Windows SDK i CMake 3.21 ili noviji. U **Developer PowerShell for VS 2022**
otvori koren repozitorijuma i pokreni

```powershell
cmake --preset windows
cmake --build --preset windows
ctest --preset windows
```

Prva komanda prema [podešavanjima](CMakePresets.json) generiše Visual Studio rešenje
`build\windows\IKP25.sln`. U njemu koristi konfiguraciju **Debug | x64**.
Druga komanda gradi biblioteke i programe. Treća pokreće testove.

## Prijem poruka i fajlova

Za ispis poruka u konzoli pokreni primaoca na lokalnoj adresi `127.0.0.1:9000`.

```powershell
.\build\windows\Debug\receiver.exe
```

Za binarne fajlove odaberi postojeći direktorijum. Svaka pristigla poruka
dobija prvo slobodno ime od `poruka-000001.bin` nadalje. Sadržaj se čuva
bajt po bajt. Format paketa v1 ne prenosi ime fajla.

```powershell
New-Item -ItemType Directory -Force .\build\primljeno
.\build\windows\Debug\receiver.exe --port 9000 --window 8 --out .\build\primljeno
```

- Za prijem sa drugog računara dodaj `--lan`. Time primalac sluša na svim
  lokalnim IPv4 adresama. Koristi ga u kontrolisanoj testnoj mreži.
- `--port` bira UDP port od 1 do 65535. `--window` bira 1 do 64 segmenta.
  Za početnu proveru koristi isti prozor na obe strane.
- **Ctrl+C** zaustavlja prijem i prazni red već prihvaćenih poruka.
  `receiver.exe --check` kratko pokreće prijemnu nit na slobodnom portu.

Primalac obrađuje jedan prenos do 16 MiB istovremeno. Za novu poruku
koristi novi identifikator prenosa. [Pravila potvrđivanja i ponavljanja](docs/decisions.md#prijem-poruka)
važe i kada se izgubi poslednji ACK.

## Slanje poruka i fajlova

Dok primalac radi, u drugom terminalu pokreni pošiljaoca. Svako
pokretanje šalje jednu poruku. Tekst se prenosi u UTF-8, a fajl do
16 MiB prenosi se bajt po bajt. Za fajl pokreni primaoca sa `--out`.

```powershell
.\build\windows\Debug\sender.exe --text "Ćao, svijete!"
.\build\windows\Debug\sender.exe --file ".\primer.bin"
.\build\windows\Debug\sender.exe --host 127.0.0.1 --port 9000 --window 8 --file ".\primer.bin"
```

Podrazumevani primalac je `127.0.0.1:9000` i prozor je 8. Za drugi
računar prosledi njegovu IPv4 adresu i port izabran kod primaoca.
Pošiljalac izlazi s kodom 0 nakon svih potvrda, 1 pri grešci ili 130
nakon prekida sa **Ctrl+C**. Opcija `--check` samo proverava soket.

## Šta se proverava

| Test | Očekivano ponašanje |
| --- | --- |
| `buffer_pool` | Blokovi su nezavisni. Pun pool odbija zahtev, oslobođeni blok može ponovo da se koristi, a dvostruko vraćanje se odbija. |
| `protocol_config` | Veličina segmenta i prozora odgovara kapacitetu pool-a, a rokovi i broj pokušaja su ispravni. |
| `receive_window` | Proveravaju se redosled, duplikati, CRC, granice prozora, pun red, istek roka i 10.000 poruka u memoriji. |
| `packet_format` | DATA i ACK se zapisuju i čitaju u mrežnom formatu. Proveravaju se CRC, dužina, kraći poslednji segment i poklapanje ACK-a. |
| `send_window` | Proveravaju se slanje više segmenata, pomeranje prozora, ponovno slanje nepotvrđenog segmenta, rokovi i ponovno korišćenje pool-a. |
| `protocol_integration` | Oba prozora razmenjuju DATA i ACK u memoriji. Proveravaju se gubici, oštećenje, promena redosleda, duplikati, oporavak posle neuspeha i 10.000 pojedinačnih isporuka. |
| `message_queue` | Proveravaju se kapacitet, redosled, prelazak preko kraja niza, predaja 10.000 poruka između niti i buđenje pri gašenju. |
| `sender_startup` | Pošiljalac može da otvori neblokirajući WinSock2 soket i završi rad. |
| `receiver_startup` | Primalac otvara soket, pokreće i zaustavlja prijemnu nit. |
| `receiver_loopback` | Test šalje UDP segmente prijemnoj niti, proverava ACK, red, jednu isporuku, sadržaj fajla i gašenje. |
| `sender_loopback` | Konzolni pošiljalac šalje UTF-8 tekst i višesegmentni binarni fajl prijemnoj niti. Test poredi primljene bajtove i proverava jednu isporuku po prenosu. |
| `udp_batch_10000` | Isti predajni i prijemni kod razmeni 10.000 poruka preko lokalnog UDP-a. Test proverava potvrde, sadržaj i jedinstvenost isporuke. |
| `udp_loopback` | Dva lokalna soketa razmene binarni datagram. Test proverava i istek roka i čitanje sa praznog neblokirajućeg soketa. |

Na macOS-u i Linuxu uz CMake, Make i C++17 kompajler mogu da se pokrenu
testovi pool-a, konfiguracije, formata paketa i oba prozora, uključujući njihovu integraciju.
Za red, aplikacije i WinSock2 testove potreban je Windows.

```sh
cmake --preset portable
cmake --build --preset portable
ctest --preset portable
```

Za dodatnu [simulaciju prenosa 10 MiB](docs/testiranje.md#simulacija-bez-soketa)
pokreni `./build/portable/protocol_integration_tests --stress`.
Simulacija koristi kontrolisani sat. Propusnost se meri zasebno na Windowsu.

[GitHub Actions](.github/workflows/build.yml) koristi iste komande na
Windowsu i macOS-u za pull requestove i izmene na grani `main`.

## Organizacija koda

| Putanja | Namena |
| --- | --- |
| [sender/](sender/) i [receiver/](receiver/) | Konzolne aplikacije i izlaz primljenih poruka |
| [SendWindow](protocol/SendWindow.h) | Predajni prozor i ponovna slanja |
| [ReceiveWindow](protocol/ReceiveWindow.h) i [Receiver](protocol/Receiver.h) | Prijemni prozor, sastavljanje poruke i Windows prijemna nit |
| [protocol/](protocol/) | Biblioteka `reliable_udp` sa podešavanjima i zajedničkim formatom DATA i ACK datagrama |
| [structures/](structures/) | Biblioteka `structures` sa pool-om segmenata i kružnim redom poruka |
| [network/](network/) | Biblioteka `network` za WinSock2, neblokirajući UDP i vremenski ograničen `select` |
| [tests/](tests/) | Testovi biblioteka i lokalne mrežne razmene |

## Planirana arhitektura

![Glavne i protokolske niti, redovi, prozori i tok UDP segmenata i potvrda](docs/arhitektura.png)

[Plan razvoja](docs/plan.md) prati dizajn tima. [Dnevnik odluka](docs/decisions.md)
objašnjava početne parametre. [Vodič za testiranje](docs/testiranje.md)
obuhvata lokalnu probu, Clumsy, merenja i gašenje. [AGENTS.md](AGENTS.md)
sadrži smernice za rad.
