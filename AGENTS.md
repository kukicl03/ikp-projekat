# IKP 25 · Smernice za rad

Tim od dva člana razvija biblioteku za pouzdan prenos preko UDP-a.
[README](README.md) opisuje trenutno stanje. Pre izmene pogledaj
odgovarajuću fazu [plana](docs/plan.md) i [dnevnik odluka](docs/decisions.md).
[Dijagram](docs/arhitektura.png) prikazuje ciljnu arhitekturu.

## Podela koda

- `sender/` i `receiver/` su konzolne aplikacije. Sloj protokola u
  `protocol/` dele obe strane. Format paketa i CRC moraju da se poklapaju.
- `network/` upravlja WinSock2 soketima. Koristi neblokirajući UDP i
  `select` sa vremenskim ograničenjem kako bi nit mogla da proverava rokove.
- `structures/` sadrži samostalno napisane strukture bez STL-a. Za svaki
  novi tip strukture dodaj testove u `tests/` i registruj ih u CTest-u.
- Za segment koristi blok iz pool-a. Svaka protokolska nit upravlja
  sopstvenim prozorom. Za deljene redove predviđene su kritične sekcije
  i semafori za stavke i slobodna mesta.

## Rad na zadatku

- Objasni na srpskom šta menjaš i kako se rezultat proverava.
- Piši C++17, odvoji deklaracije u `.h` od implementacije u `.cpp`.
  Dokumentuj metode, vlasništvo nad resursima i ponašanje pri grešci.
- Uz promene pokretanja osveži README. Izbore koji utiču na obe strane
  zapiši u dnevnik odluka. Buduće faze plana služe za orijentaciju.
- Za Windows koristi `cmake --preset windows`, `cmake --build --preset windows`
  i `ctest --preset windows`. Na macOS-u i Linuxu koristi `portable`
  za testove bez WinSock2. U izveštaju navedi koje si provere zaista pokrenuo.
- Predlog za tim je po jedna grana po zadatku, na primer `ime/prijemni-prozor`.
  U opisu izmene navedi kako druga strana može da proveri kompatibilnost.
