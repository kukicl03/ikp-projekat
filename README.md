# IKP 25 · Pouzdan prenos preko UDP-a

Tim 25 · Industrijski komunikacioni protokoli · 2026/27.

**Format paketa, kružni red i predajni prozor.** Biblioteke sadrže format
DATA i ACK datagrama sa CRC proverom, red poruka i predajni prozor.
Aplikacije još proveravaju
podešavanja, otvaraju zasebne neblokirajuće UDP sokete na `127.0.0.1` i
zatvaraju ih pri izlasku. Oba programa se odmah završavaju. Razmenu jednog
datagrama proverava test `udp_loopback`. Pouzdan prenos poruka i fajlova
je sledeći deo razvoja.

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
Druga komanda gradi biblioteke i programe. Treća pokreće osam provera.
Za ručnu proveru pokretanja možeš izvršiti programe bilo kojim redom.

```powershell
.\build\windows\Debug\sender.exe
.\build\windows\Debug\receiver.exe
```

## Šta se proverava

| Test | Očekivano ponašanje |
| --- | --- |
| `buffer_pool` | Blokovi su nezavisni. Pun pool odbija zahtev, oslobođeni blok može ponovo da se koristi, a dvostruko vraćanje se odbija. |
| `protocol_config` | Veličina segmenta i prozora odgovara kapacitetu pool-a, a rokovi i broj pokušaja su ispravni. |
| `packet_format` | DATA i ACK se zapisuju i čitaju u mrežnom formatu. Proveravaju se CRC, dužina, kraći poslednji segment i poklapanje ACK-a. |
| `send_window` | Proveravaju se slanje više segmenata, pomeranje prozora, ponovno slanje nepotvrđenog segmenta, rokovi i ponovno korišćenje pool-a. |
| `message_queue` | Proveravaju se kapacitet, redosled, prelazak preko kraja niza, predaja 10.000 poruka između niti i buđenje pri gašenju. |
| `sender_startup` | Pošiljalac može da otvori neblokirajući WinSock2 soket i završi rad. |
| `receiver_startup` | Primalac može da otvori soket, pozove `select` i završi rad. |
| `udp_loopback` | Dva lokalna soketa razmene binarni datagram. Test proverava i istek roka i čitanje sa praznog neblokirajućeg soketa. |

Na macOS-u i Linuxu uz CMake, Make i C++17 kompajler mogu da se pokrenu
prve četiri provere. Za test reda, aplikacije i mrežne provere potreban je Windows.

```sh
cmake --preset portable
cmake --build --preset portable
ctest --preset portable
```

[GitHub Actions](.github/workflows/build.yml) koristi iste komande na
Windowsu i macOS-u za pull requestove i izmene na grani `main`.

## Organizacija koda

| Putanja | Namena |
| --- | --- |
| [sender/](sender/) i [receiver/](receiver/) | Odvojene konzolne aplikacije pošiljaoca i primaoca |
| [protocol/](protocol/) | Biblioteka `reliable_udp` sa podešavanjima, formatom datagrama i predajnim prozorom |
| [structures/](structures/) | Biblioteka `structures` sa pool-om segmenata i kružnim redom poruka |
| [network/](network/) | Biblioteka `network` za WinSock2, neblokirajući UDP i vremenski ograničen `select` |
| [tests/](tests/) | Testovi biblioteka i lokalne mrežne razmene |

## Planirana arhitektura

![Glavne i protokolske niti, redovi, prozori i tok UDP segmenata i potvrda](docs/arhitektura.png)

[Plan razvoja](docs/plan.md) prati dizajn tima. [Dnevnik odluka](docs/decisions.md)
objašnjava početne parametre. [Plan testiranja](docs/testiranje.md) navodi
merenja za završni izveštaj. [AGENTS.md](AGENTS.md) sadrži smernice za rad.
