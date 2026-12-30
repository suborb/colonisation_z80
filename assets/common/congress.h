/* made by tools/mkdata.py from tools/congress.py: do not edit */
#define NFATHERS 25
#define NCAT 5
#define LIBERTY0 0
#define NEXT_FATHER0 255
static const uint8_t fathers0[4] = {0, 0, 0, 0};
static const uint8_t father_cat[25] = {0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4};
static const uint8_t father_weight[75] = {2, 8, 6, 0, 5, 8, 9, 1, 0, 2, 4, 8, 2, 6, 10, 2, 10, 10, 3, 5, 7, 5, 10, 5, 10, 1, 0, 7, 5, 3, 6, 5, 1, 0, 4, 10, 10, 2, 1, 4, 8, 6, 0, 6, 7, 4, 5, 6, 7, 5, 3, 1, 2, 8, 0, 4, 6, 5, 5, 5, 7, 4, 1, 8, 5, 2, 6, 6, 1, 3, 8, 3, 0, 5, 10};      /* before 1600, before 1700, after */
static const char *const father_name[25] = {"Adam Smith", "Jakob Fugger", "Peter Minuit", "Peter Stuyvesant", "Jan de Witt", "Ferdinand Magellan", "Francisco Coronado", "Hernando de Soto", "Henry Hudson", "Sieur De La Salle", "Hernan Cortes", "George Washington", "Paul Revere", "Francis Drake", "John Paul Jones", "Thomas Jefferson", "Pocahontas", "Thomas Paine", "Simon Bolivar", "Benjamin Franklin", "William Brewster", "William Penn", "Jean de Brebeuf", "Juan de Sepulveda", "Bartolme de las Casas"};
static const char *const father_effect[25] = {"Factories can be built", "All boycotts are lifted", "Indian land costs nothing", "Custom houses can be built", "Trade with foreign colonies", "Faster ships", "Scouts always return safely", "Better luck in lost cities", "Fur trappers produce double", "Stockades for colonies of 3", "More treasure from conquests", "Victorious soldiers promoted", "Colonists take up muskets", "Privateers 50% stronger", "A free frigate", "Liberty bells +50%", "Indian alarm is halved", "More bells as taxes rise", "Sons of Liberty +20%", "European powers offer peace", "You choose who emigrates", "Crosses from preachers +50%", "All missionaries are experts", "More Indian converts", "Converts become colonists"};
static const char *const cat_name[NCAT] = {"Trade", "Explorer", "Military", "Politics", "Religion"};
