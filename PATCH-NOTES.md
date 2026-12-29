# GTA VI Real Vehicles Pack - Car Fix 2.1
Patch notes, 28 December 2026

For Real Vehicles Pack 1.0.0-wip on GTA VI 1.0.2.1.
Works with Darner (v2026.12.27.01), LarpMoreBetter (LMB) 0.9.1 and Vodka. See "Supported versions".

## How to install
1. Install the Real Vehicles Pack first, if you haven't already (install.bat does this and downloads about 3.7 GB).
2. Extract this zip anywhere, or over your pack folder.
3. Close the game and run fix-cars.bat. It takes about 5 to 10 minutes and needs about 4 GB free on the game's drive.

- To go back: undo-car-fix.bat restores the original cars.

## Supported versions

| | Version | Status |
|---|---|---|
| Darner | v2026.12.27.01, native PC version | Pack confirmed loading in game |
| LarpMoreBetter (LMB) | 0.9.1 | Pack confirmed loading in game |
| LarpMoreBetter (LMB) | 0.8.1 | Should work, not confirmed |
| Vodka | 0.8.x and 0.9.0 or newer | Supported by the original pack, not tested with this fix |

Other Darner and LMB versions may work but haven't been tried. LMB can update itself without renaming its folder, so check the version in README.txt inside it, not the folder name.

## Darner and LMB support
The original pack only worked with Vodka. It now also works with **Darner** and **LarpMoreBetter (LMB)**.

- **install.bat** lets you pick your launcher, finds Darner's game folder and puts the pack's loader in the right place.
- **Your other mods stay on.** On Darner, toggle.bat switches only this pack's loader.
- **Kerosene:** the spawn list with the real car names is installed for Darner too, if you have Kerosene.
- **Before installing on Darner:** put darner.exe in the game folder and start the game through it once.
- fix-cars.bat and undo-car-fix.bat work with all three launchers.


## New in 2.1

### Crash fix
- **Chevrolet Camaro SS Convertible:** fixed the crash when you spawn it and get in. The new tail light material from 2.0 had an error that made the game read bad memory.
- **Tesla Model S P90D and Dodge Charger SRT8 (2006):** both had the same error and could have crashed too. Fixed.

### Doors
- **All cars with doors were checked, and 104 were corrected** (full list at the end). Parts that belong to a door now move with it, on both sides.
- **Mirrors:** on 35 cars the whole mirror, or part of it, stayed on the body when the door opened.
- **Handles, chrome strips and moldings** no longer float in the open doorway.
- **Window glass** moves with its door. Rear quarter windows that swung out with the door now stay on the body.
- **Body parts stay put:** sill strips, seals and dashboard pieces no longer swing out with a door.
- **Tesla Model S P90D:** door handles, chrome window strips, mirrors and rear windows all follow the doors.
- **Chevrolet El Camino (1973) and Dodge Viper SRT-10:** the outer door panel used to stay shut. The whole door opens now.
- **Ford F-350 Super Duty (2008):** the rear doors open. Before, they were part of the body.


## New in 2.0

### All cars
- **Brake and tail lights:** one even red light instead of dozens of separate dots.
- **Headlights:** clear glass. The ribs, bubbles, grids and scratches are gone.
- **Paint:** panels on 154 vehicles no longer flip between normal paint and a chrome mirror as the camera moves.
- **Hoods and trunks:** every car was checked, and 94 were corrected (full list at the end). Panels that never opened now do. Lamps, badges, wings, trim and glass move with the panel they sit on, and body parts no longer lift with it.
- **License plates:** on 15 vehicles the plate now moves with the part it is mounted on. 19 vehicles had a plate sunk into the bodywork, and it now sits flush.
- **Panel undersides:** the Camaro and 7 other cars had a hood or trunk with only a top skin. They now have an underside too.

### Chevrolet Camaro SS Convertible
- The hood and trunk open. Before, both were fixed to the chassis.
- Removed the second license plate modeled into the rear.
- Fixed the bump on the left front of the hood. A hidden bumper panel was poking through. Also updated hood with vents.
- Tail lights glow evenly, and their glass no longer floats when the trunk opens.
- The rear wing opens with the trunk.

### Tesla Model S P90D
- Trunk trim, chrome bar, badges and license plate move with the trunk.
- The outer tail lights stay on the body instead of lifting with the trunk.
- Both halves of the tail lights now match.
- Closed the gaps between the glass roof, the doors and the windshield.
- Clear headlights.

### Jaguar XE SV Project 8
- Inner tail lights and the whole rear wing move with the trunk.
- The license plate is no longer cut off at the bottom.
- Headlight bubbles and chrome paint patches fixed.

### Chevrolet Corvette C8 Stingray
- Headlights no longer look hazy or blue-white. Their housings had been built out of glass.

### Dodge Charger SRT Hellcat (2020)
- Headlight lenses are clear instead of amber. The same fix went to the BMW M3 CS, Rolls-Royce Cullinan, Range Rover, VW Jetta, Toyota RAV4 and Audi RS7, and to the left headlight of the 1970 Ford F-100.


## Damage and cosmetic changes
- **Damage:** doors, trunks and other panels no longer stretch when a car is hit. All cars. (This may be still buggy and may need additional fixes.
- **Chrome and trim:** no more stripes across bumpers, grilles, mirrors and interiors. All cars.
- **Missing pieces:** parts the game was skipping now show up, such as the Camaro's rear deck. 45 models.
- **Paint:** the one finish that turned some cars into a mirror is now as glossy as the others.
- **Ride height:** cars and SUVs no longer turn up lifted or on oversized wheels. Trucks still can.
- **Dodge Chargers:** diffused tail lights on both the 2006 and the 2020 car.
- **Tesla Model S:** glossy black roof, and the roll cage is gone.
- **Camaro:** a louvered vent on each side of the hood, and no scoop sticking through it.


## Known issues
- **Doors, Pininfarina Battista:** the roof strip above the door stays on the body, and the top edge of the open door looks ragged up close.
- **Doors from a distance:** on some cars, small door parts may still stay behind when you see the car from farther away.
This version was checked on the files and in offline renders, not in the running game. Please report anything that looks off.

- **Cabin flicker, Porsche Cayman GT4:** light strips can blink inside the cabin. Cause not confirmed. It may be the game's own sunlight.
- **Tan rear glass, Porsche Cayman GT4:** the open hatch can look tan and opaque. The model data looks correct, so this is probably a reflection.
- **Empty space under the panel:** some cars never had an engine bay or trunk interior modeled. These include the Camaro, Bentley Continental GT, Audi RS5, Honda Accord, 1957 Ford Fairlane and the BMW M3 CS (hood).
- **Panels that stay shut:** the Shelby Daytona Coupe's hood and the Pininfarina Battista's front, because the whole front end is one piece. The Baja Bug has no engine lid.
- **Pickup tailgates** don't open. The pack merged the bed into the body.
- **Headlights that may still look off:** Ford Thunderbird (gray lens), Ford Explorer ST, Ford Expedition and Infiniti G35 (may look smoked), Ram 3500 (no outer glass).
- **Range Rover:** the "N" in the tailgate lettering is missing.


## Cars with corrected doors (104)
- AMC Javelin Defiant (1972)
- Audi RS 3 Sedan (2020)
- Audi RS7 Sportback C8 (2020)
- BMW M3 CS G80
- BMW M4 Competition Convertible G83 (2021)
- BMW M5 E60
- BMW X5 G05 (2024)
- Buick LeSabre Estate Wagon
- Buick Roadmaster sedan (1996)
- Cadillac CTS-V (2016)
- Cadillac Eldorado (1978)
- Cadillac Escalade-V (2023)
- Cadillac Fleetwood Brougham (1985)
- Cadillac Seville STS (1988)
- Chevrolet Apache (1958)
- Chevrolet Aveo Hatchback (2011)
- Chevrolet C10 (1966)
- Chevrolet Camaro SS Convertible (2020)
- Chevrolet Corvette Sting Ray C2
- Chevrolet El Camino (1973)
- Chevrolet El Camino SS (1970)
- Chevrolet Impala LTZ (2015)
- Chevrolet Impala SS (1996)
- Chevrolet Impala Sport Sedan (1967)
- Chevrolet Impala Wagon (1981)
- Chevrolet Malibu (1979)
- Chevrolet Silverado (1986)
- Chevrolet Silverado XL (1986)
- Chevrolet Suburban (2008)
- Chevrolet Suburban (2016)
- Chrysler Sebring (2001)
- Dodge Challenger R/T (1970)
- Dodge Challenger SRT Hellcat Redeye
- Dodge Charger SRT Hellcat (2020)
- Dodge Charger SRT8 (2006)
- Dodge Durango (2000)
- Dodge Durango SRT (2018)
- Dodge Ram 1500 Monster (1999)
- Dodge Ram 3500 Single Cab (1994–2001)
- Dodge Viper SRT-10
- Ferrari 250 GTO
- Ford Bronco Pickup (2021)
- Ford Bronco XLT Open (1980)
- Ford Crown Victoria (1996)
- Ford Crown Victoria (2011)
- Ford Expedition (2024)
- Ford Explorer ST (2020)
- Ford Explorer XLT (1995)
- Ford F-100 (1956)
- Ford F-100 (1970)
- Ford F-150 Raptor (2018)
- Ford F-350 Super Duty (2008)
- Ford F-450 Platinum Monster (2021)
- Ford F-450 Twin Turbo
- Ford Fairlane 500 Sunliner
- Ford Mustang GT Baja (1965)
- Ford Mustang GT Convertible (1965)
- Ford Ranger Double Cab (2015)
- Ford Ranger Raptor (2019)
- Ford Taurus (2013-19)
- Ford V-8 Coupe (1932)
- GMC Syclone (1991)
- Honda Civic Type R FK8 (2018)
- Infiniti G35 Coupe (2003)
- Italdesign Zerouno Duerta
- Jeep Gladiator Rubicon (2020)
- Jeep Wrangler Rubicon 392 (2021)
- Lamborghini Aventador SV
- Lamborghini Diablo SV
- Lamborghini Huracan LP 610-4
- Lamborghini Urus
- Land Rover Range Rover (2022)
- Land Rover Range Rover Vogue (2015)
- Lexus GS 300 (1998)
- Lexus IS 300 XE10 (2001)
- Lexus RC F (2015)
- Lincoln Continental (1962)
- Lincoln Navigator (2020)
- Mercedes-AMG S63 W222
- Mercedes-Benz G 63 AMG (2012)
- Mercedes-Benz GL 63 AMG
- Mercury Cougar Eliminator (1970)
- Mercury Marauder Park Lane
- Mitsubishi Eclipse GSX
- Mitsubishi Eclipse GT (2006)
- Nissan Patrol Y60 (1997)
- Nissan Skyline GT-R (R32)
- Oldsmobile Hurst/Olds 442 (1969)
- Pininfarina Battista
- Pontiac Firebird Trans Am (1977)
- Porsche 911 Turbo (930)
- Porsche Macan Turbo (2019)
- Porsche Taycan Turbo S
- Ram 1500 TRX (2021)
- Ram 3500 (2017)
- Rolls-Royce Cullinan
- Rolls-Royce Dawn (2017)
- Shelby Cobra Daytona Coupe
- Tesla Model S P90D (2016)
- Toyota Corolla Levin AE86
- Toyota Hilux SR5 (1985)
- Toyota RAV4 Limited Hybrid (2024)
- Toyota Tundra TRD Pro (2020)
- Volkswagen Baja Bug (1969)


## Cars with corrected hoods or trunks (94)
- AMC Javelin Defiant (1972)
- Audi RS 3 Sedan (2020)
- Audi RS5 Coupe (2018)
- Audi RS7 Sportback C8 (2020)
- BMW M3 CS G80
- BMW M4 Competition Convertible G83 (2021)
- BMW M5 E60
- BMW X5 G05 (2024)
- Bentley Continental GT (2018)
- Buick LeSabre Estate Wagon
- Buick Roadmaster sedan (1996)
- Cadillac CTS-V (2016)
- Cadillac Eldorado (1978)
- Cadillac Fleetwood Brougham (1985)
- Cadillac Seville STS (1988)
- Chevrolet Aveo Hatchback (2011)
- Chevrolet C10 (1966)
- Chevrolet Camaro SS Convertible (2020)
- Chevrolet Corvette C7 Stingray
- Chevrolet El Camino (1973)
- Chevrolet El Camino SS (1970)
- Chevrolet Impala LTZ (2015)
- Chevrolet Impala SS (1996)
- Chevrolet Impala Sport Sedan (1967)
- Chevrolet Malibu (1979)
- Chevrolet Nova (1969)
- Chrysler 300 SRT8 (2012)
- Chrysler Sebring (2001)
- Dodge Challenger R/T (1970)
- Dodge Challenger SRT Hellcat Redeye
- Dodge Charger SRT Hellcat (2020)
- Dodge Charger SRT8 (2006)
- Dodge Durango SRT (2018)
- Dodge Ram 1500 Monster (1999)
- Dodge Ram 3500 Single Cab (1994–2001)
- Ferrari 250 GTO
- Ferrari Portofino
- Ferrari SF90 Stradale
- Ford Crown Victoria (1996)
- Ford Crown Victoria (2011)
- Ford Expedition (2024)
- Ford Explorer ST (2020)
- Ford Explorer XLT (1995)
- Ford F-100 (1970)
- Ford F-150 Raptor (2018)
- Ford Fairlane 500 Sunliner
- Ford Mustang GT (2005)
- Ford Mustang GT Convertible (2019)
- Ford Mustang SVT Cobra R (2000)
- Ford Ranger Raptor (2019)
- Ford Thunderbird LX (1994)
- Honda Accord Sport 2.0T (2020)
- Honda CR-X Si (1991)
- Honda Civic Type R FK8 (2018)
- Infiniti G35 Coupe (2003)
- Italdesign Zerouno Duerta
- Jaguar XE SV Project 8
- Jeep Gladiator Rubicon (2020)
- Jeep Wrangler (1986)
- Jeep Wrangler Rubicon 392 (2021)
- Lamborghini Diablo SV
- Lamborghini Huracan LP 610-4
- Land Rover Range Rover Vogue (2015)
- Lexus GS 300 (1998)
- Lexus IS 300 XE10 (2001)
- Lexus RC F (2015)
- Lincoln Navigator (2020)
- Mazda MX-5 Miata (NA)
- Mercedes-AMG S63 W222
- Mercedes-Benz G 63 AMG (2012)
- Mercedes-Benz GL 63 AMG
- Mercedes-Maybach Vision 6 (2016)
- Mercury Cougar Eliminator (1970)
- Mitsubishi Eclipse GSX
- Nissan Cima Y33
- Nissan Patrol Y60 (1997)
- Nissan Skyline GT-R (R32)
- Opel Insignia OPC (2010)
- Pininfarina Battista
- Polaris Ranger XP 1000
- Pontiac Firebird S/E (1982)
- Pontiac Firebird Trans Am (1977)
- Porsche 718 Cayman GT4
- Porsche 911 GT3 (992)
- Porsche Macan Turbo (2019)
- Porsche Taycan Turbo S
- Rolls-Royce Cullinan
- Shelby Cobra Daytona Coupe
- Tesla Model S P90D (2016)
- Toyota Camry GLi XV30 (2006)
- Toyota Corolla Levin AE86
- Toyota RAV4 Limited Hybrid (2024)
- Volkswagen Baja Bug (1969)
- Volkswagen Jetta SEL 1.8T (2015)


## Cars with re-seated license plates (19)
- Bentley Continental GT (2018)
- Chevrolet Corvette C7 Stingray
- Chevrolet Corvette Sting Ray C2
- Chevrolet Impala Wagon (1981)
- Dodge Charger SRT Hellcat (2020)
- Ferrari Portofino
- Ferrari SF90 Stradale
- Ford Crown Victoria (1996)
- Ford Crown Victoria (2011)
- Honda Civic Type R FK8 (2018)
- Italdesign Zerouno Duerta
- Jaguar XE SV Project 8
- Lamborghini Aventador SV
- Lamborghini Diablo SV
- Lamborghini Huracan LP 610-4
- Lincoln Navigator (2020)
- Mazda MX-5 Miata (NA)
- Mitsubishi Eclipse GSX
- Shelby Cobra Daytona Coupe
