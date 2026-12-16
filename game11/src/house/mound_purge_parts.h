struct PurgeTable { int table; const short* bad; int bad_count; const short* good; int good_count; };
constexpr short kPurgeBad0[] = {442, 700, 701, 702, 703, 704};
constexpr short kPurgeGood0[] = {300, 304, 305, 307, 310, 311, 316, 320};
constexpr short kPurgeBad1[] = {700, 701, 702, 703, 704, 705, 706};
constexpr short kPurgeGood1[] = {300, 305, 306, 309, 310};
constexpr short kPurgeBad2[] = {-2, 700, 701, 703, 704};
constexpr short kPurgeGood2[] = {300, 304, 306, 307, 309, 312, 321, 324};
constexpr short kPurgeBad3[] = {700, 701, 702, 703, 704, 705, 706, 707, 10302, 10303};
constexpr short kPurgeGood3[] = {304, 306, 307, 308, 311, 318, 322, 323, 324};
constexpr short kPurgeBad4[] = {700, 701, 702, 703, 704, 705, 706, 707, 10302, 10303};
constexpr short kPurgeGood4[] = {304, 306, 307, 308, 311, 318, 322, 323, 324};
constexpr short kPurgeBad6[] = {-2, 700, 701, 704, 705, 706};
constexpr short kPurgeGood6[] = {301, 303, 327};
constexpr short kPurgeBad7[] = {-2, 700, 701, 702};
constexpr short kPurgeGood7[] = {300, 302, 303, 304, 305, 308};
constexpr short kPurgeBad8[] = {-2, 700, 701, 702, 703, 704};
constexpr short kPurgeGood8[] = {300, 301, 304, 305, 306, 307, 310, 322, 333, 340};
constexpr short kPurgeBad9[] = {-2, 700, 701, 703, 704};
constexpr short kPurgeGood9[] = {300, 303, 310, 321, 328};
constexpr short kPurgeBad10[] = {700, 701, 702, 703, 704, 705, 706};
constexpr short kPurgeGood10[] = {302, 305, 306, 308};
constexpr PurgeTable kPurgeTables[] = {
    {0, kPurgeBad0, 6, kPurgeGood0, 8},
    {1, kPurgeBad1, 7, kPurgeGood1, 5},
    {2, kPurgeBad2, 5, kPurgeGood2, 8},
    {3, kPurgeBad3, 10, kPurgeGood3, 9},
    {4, kPurgeBad4, 10, kPurgeGood4, 9},
    {6, kPurgeBad6, 6, kPurgeGood6, 3},
    {7, kPurgeBad7, 4, kPurgeGood7, 6},
    {8, kPurgeBad8, 6, kPurgeGood8, 10},
    {9, kPurgeBad9, 5, kPurgeGood9, 5},
    {10, kPurgeBad10, 7, kPurgeGood10, 4}};
constexpr const char* kPurgeBirthDisorders[] = {"Autism", "Tourettes", "Narcolepsy", "Albinism", "Diabetes", "Dyslexia", "Dwarfism", "PrimordialDwarf", "WobblyCat", "GlassBones", "Anemia", "SpinaBifida", "WilliamsSyndrome", "SavantSyndrome", "Tachysensia", "DownsSyndrome", "Depression", "OCD", "Tourettes", "Bipolar", "Schizophrenia", "ADHD"};
