;Colonization Terrain info
;17/3/98
;Fixed the inbuilt corrections that Amiga makes
;
;17/9/98 - Modified to Z80asm


          org  30000

;Unforested stuff
;Properties move cost,ambush
;Production food,sugar,tabacco,cloth,furs,lumber,ore,silver,fish

.terrain_hash

          defw   .d_tundra
          defw   .d_desert
          defw   .d_plains
          defw   .d_praire
          defw   .d_grassland
          defw   .d_savannah
          defw   .d_marsh
          defw   .d_swamp
          defw   .d_boreal
          defw   .d_scrub
          defw   .d_mixed
          defw   .d_broadleaf
          defw   .d_conifer
          defw   .d_tropical
          defw   .d_wetland
          defw   .d_rain
          defw   .d_arctic
          defw   .d_ocean
          defw   .d_sealane
          defw   .d_mountains
          defw   .d_hills

..d_tundra defb   6
          defm   "Tundra"         ;name
          defb   1,0,0,0             ;properties
          defb   3,0,0,0,0,0,2,0,0   ;Production

..d_desert defb   6
          defm   "Desert"
          defb   1,0,0,0
          defb   2,0,0,1,0,0,2,0,0
          
.d_plains defb   6
          defm   "Plains"
          defb   1,0,0,0
          defb   5,0,0,2,0,0,1,0,0
     
.d_praire defb   6
          defm   "Praire"
          defb   1,0,0,0
          defb   3,0,0,3,0,0,0,0,0

.d_grassland
          defb   9
          defm   "Grassland"
          defb   1,0,0,0
          defb   3,0,3,0,0,0,0,0,0
          
.d_savannah
          defb   8
          defm   "Savannah"
          defb   1,0,0,0
          defb   4,3,0,0,0,0,0,0,0

.d_marsh  defb   5
          defm   "Marsh"
          defb   2,1,0,0
          defb   3,0,2,0,0,0,2,0,0

.d_swamp  defb   5
          defm   "Swamp"
          defb   2,1,0,0
          defb   3,2,0,0,0,0,2,0,0

;Forested..

.d_boreal defb   6
          defm   "Boreal"
          defb   2,2,0,0
          defb   1,0,0,0,3,4,1,0,0

.d_scrub  defb   5
          defm   "Scrub"
          defb   1,2,0,0
          defb   1,0,0,1,2,2,1,0,0

.d_mixed  defb   5
          defm   "Mixed"
          defb   2,2,0,0
          defb   2,0,0,1,3,6,0,0,0

.d_broadleaf
          defb   9
          defm   "Broadleaf"
          defb   2,2,0,0
          defb   1,0,0,1,2,4,0,0,0

.d_conifer
          defb   7
          defm   "Conifer"
          defb   2,2,0,0
          defb   1,0,1,0,2,6,0,0,0

.d_tropical
          defb   8
          defm   "Tropical"
          defb   2,2,0,0
          defb   2,1,0,0,2,4,0,0,0

.d_wetland
          defb   7
          defm   "Wetland"
          defb   3,2,0,0
          defb   1,0,1,0,2,4,1,0,0

.d_rain   defb   4
          defm   "Rain"
          defb   3,3,0,0
          defb   1,1,0,0,1,4,1,0,0

;Other

.d_arctic defb   6
          defm   "Arctic"
          defb   2,0,0,0
          defb   0,0,0,0,0,0,0,0,0

.d_ocean  defb   5
          defm   "Ocean"
          defb   1,0,0,0
          defb   0,0,0,0,0,0,0,0,3

.d_sealane
          defb   8
          defm   "Sea Lane"
          defb   1,0,0,0
          defb   0,0,0,0,0,0,0,0,3

.d_mountains
          defb   9
          defm   "Mountains"
          defb   3,6,0,0
          defb   0,0,0,0,0,0,4,1,0

.d_hills  defb   5
          defm   "Hills"
          defb   2,4,0,0
          defb   2,0,0,0,0,0,4,0,0


;Building info
;No of chars in name, name, no of lumber, no of tools reqd,?,no of ;residents needed,?

.d_stockade
          defb   8
          defm   "Stockade"
          defb   64,0,3,3,0

.d_fort
          defb   4
          defm   "Fort"
          defb   120,10,3,3,10

.d_fortress
;NB change 320 to 250 so fit in bytes...
          defb   8
          defm   "Fortress"
          defb   250,20,3,8,15

.d_armory
          defb   6
          defm   "Armory"
          defb   52,0,1,1,15

.d_magazine
          defb   8
          defm   "Magazine"
          defb   120,5,18,10

.d_arsenal
          defb   7
          defm   "Arsenal"
          defb   240,10,1,8,15

.d_docks
          defb   5
          defm   "Docks"
          defb   52,0,4,1,5
        
.d_drydock  
          defb   7
          defm   "Drydock"
          defb   80,5,4,4,10

.d_shipyard
          defb   8
          defm   "Shipyard"
          defb   240,10,4,8,15

;Skipping townhall stuff

.d_schoolhouse
          defb   11
          defm   "Schoolhouse"
          defb   64,0,1,4,5

.d_college
          defb   7
          defm   "College"
          defb   160,5,1,8,10

.d_university
          defb   10
          defm   "University"
          defb   200,10,1,10,15

.d_warehouse
          defb   9
          defm   "Warehouse"
          defb   80,0,1,1,5

.d_wareexpansion
          defb   19
          defm   "Warehouse Expansion"
          defb   80,2,1,1,5

.d_stable
          defb   6
          defm   "Stable"
          defb   64,0,0,1,5

.d_customhouse
          defb   12
          defm   "Custom House"
          defb   160,5,0,1,15

.d_printingpress
          defb   14
          defm   "Printing Press"
          defb   52,2,0,1,5
          
.d_newspaper
          defb   9
          defm   "Newspaper"
          defb   120,5,0,4,10

.d_weavershouse
          defb   14
          defm   "Weaver"&39&"s House"
          defb   64,0,0,1,0

.d_weaversshop
          defb   13
          defm   "Weaver"&39&"s Shop"
          defb   64,2,0,1,5

.d_tobacconisthouse
          defb   19
          defm   "Tobacconist"&39&"s House"
          defb   64,0,0,1,0
          
.d_tobacconistshop
          defb   19
          defm   "Tobacconist"&39&"s Shop"
          defb   64,2,0,1,0

.d_cigarfactory
          defb   13
          defm   "Cigar Factory"
          defb   160,10,0,8,15

.d_rumdistillershouse
          defb   21
          defm   "Rum Distiller"&39&"s House"
          defb   64,0,0,1,0
     
.d_rumdistillery
          defb   14
          defm   "Rum Distillery"
          defb   64,2,0,1,5

.d_rumfactory
          defb   11
          defm   "Rum Factory"
          defb   160,10,0,8,15

;Skipping Capitol stuff..

.d_furtradershouse
          defb   18
          defm   "Fur Trader"&39&"s House"
          defb   56,0,0,1,0

.d_furtraderspost
          defb   16
          defm   "Fur Trading Post" 
          defb   56,2,0,1,5

.d_furfactory
          defb   11
          defm   "Fur Factory"
          defb   160,10,0,6,15

.d_carpentershouse
          defb   16
          defm   "Carpenter"&39&"s Shop"
          defb   39,0,1,1,0

.d_lumbermill
          defb   11
          defm   "Lumber Mill"
          defb   52,0,1,3,10

.d_church
          defb   6
          defm   "Church"
          defb   64,0,2,3,5

.d_cathedral
          defb   9
          defm   "Cathedral"
          defb   176,10,2,16,15

.d_blacksmithshouse
          defb   18
          defm   "Blacksmith"&39&"s House"
          defb   64,0,0,1,0

.d_blacksmithsshop
          defb   17
          defm   "Blacksmith"&39&"s Shop"
          defb   64,2,0,1,5

.d_ironworks
          defb   10
          defm   "Iron Works"
          defb   240,10,0,8,15

;Cargo types...





;Mames of woodcut pictures
;Colour first byte, then name

.woodcut  defb   3
          defm   "A New World"  ;not got
          defb   3
          defm   "Discovery of the New World"
          defb   3
          defm   "Building a colony"
          defb   3
          defm   "Meeting the natives"
          defb   6
          defm   "The Aztec Empire"
          defb   6
          defm   "The Inca Empire"
          defb   3
          defm   "Discovery of the Pacific Ocean"
          defb   3
          defm   "Entering Indian Village"
          defb   3
          defm   "The Fountain of Youth"
          defb   3
          defm   "Meeting Fellow Europeans"
          defb   3
          defm   "Colony Burned"     ;not got
          defb   3
          defm   "Colony Destroyed"  ;not got
          defb   3
          defm   "Indian Raid"
          defb   3
          defm   "Declaration of Independence"

