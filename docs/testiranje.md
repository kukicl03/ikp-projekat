# Plan testiranja i predaje

Početne provere opisane su u [README-u](../README.md). Sledeća merenja
predviđena su za radnu verziju protokola. Rezultati se upisuju posle
izvršenih testova na Windowsu.

## Funkcionalne provere

1. Poslati mali broj poruka, zatim približno 10.000 zahteva. Uporediti
   broj uspešnih, neuspešnih i ponovljenih isporuka sa brojem zahteva.
2. Pomoću [Clumsy](https://jagt.github.io/clumsy/) na testnom UDP saobraćaju
   proveriti gubitak, dupliranje i promenu redosleda paketa. Posebno
   proveriti gubitak ACK-a za poslednji segment.
3. Kontrolisano izmeniti bajt posle računanja CRC-a. Neispravan segment
   mora da bude odbačen. Proveriti da ponovljeni ispravan segment dovodi
   do potpune poruke i da nema dvostruke isporuke.
4. Zaustaviti obe aplikacije u mirovanju i tokom prenosa. Proveriti
   završetak niti, zatvaranje soketa i drugih handle-ova i vraćanje blokova.

## Dva predložena stres testa

Konačne scenarije dogovoriti sa asistentima.

| Test | Menjati | Držati isto | Provera |
| --- | --- | --- | --- |
| Prenos fajla od 10 MB | Gubitak od 0%, 5% i 20% | Fajl, prozor, segment, računari | Uporediti sadržaj, trajanje, broj ponovnih slanja i uspešnost. |
| Veličina prozora | Npr. 1, 2, 4, 8, 16, 32, 64 segmenta | Fajl, veličina segmenta, uslovi mreže | Izmeriti korisnu propusnost i utrošak resursa za svaki prozor. |

Za svaku kombinaciju ponoviti prenos više puta. Korisna propusnost je
broj uspešno isporučenih bajtova podeljen vremenom prenosa u sekundama.
Prikazati medijanu propusnosti, neuspele prenose i potrošnju resursa.
Izbor optimalnog prozora obrazložiti izmerenim rezultatima.

U oba testa beležiti CPU, memoriju, mrežno opterećenje, broj niti i broj
promena konteksta u sekundi. Uporediti UMDH snimke pre i posle serije
prenosa i pratiti broj otvorenih handle-ova pomoću Performance Monitor-a.
Priložiti izveštaj o proveri curenja memorije i handle-ova.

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
