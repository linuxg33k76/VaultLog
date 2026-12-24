.pragma library

var EMOJIS = [
    // Books, Writing & Logs
    { e: "📓", n: "Notebook", k: "journal diary log book notes" },
    { e: "📔", n: "Decorative Notebook", k: "journal diary book cover" },
    { e: "📕", n: "Closed Book", k: "red book journal log read" },
    { e: "📗", n: "Green Book", k: "book journal nature reading" },
    { e: "📘", n: "Blue Book", k: "book journal vault manual guide" },
    { e: "📙", n: "Orange Book", k: "book journal amber notes" },
    { e: "📚", n: "Books", k: "library reading study stack archive" },
    { e: "📖", n: "Open Book", k: "reading story chapter log" },
    { e: "✍️", n: "Writing Hand", k: "write pen journal notes draft author" },
    { e: "📝", n: "Memo", k: "note list write task checklist" },
    { e: "✒️", n: "Black Nib", k: "fountain pen ink write calligraphy" },
    { e: "📜", n: "Scroll", k: "document lore quest history parchment" },
    { e: "🗂️", n: "Card Index Dividers", k: "archive folder files organize" },
    { e: "📁", n: "File Folder", k: "folder archive storage project" },
    { e: "📌", n: "Pushpin", k: "pin mark reminder important" },
    { e: "🔖", n: "Bookmark", k: "ribbon mark page save" },

    // Wasteland, Travel, Outdoors & Camp
    { e: "☢️", n: "Radioactive", k: "radiation fallout wasteland nuclear hazard glow" },
    { e: "☣️", n: "Biohazard", k: "hazard toxic wasteland survival" },
    { e: "⚙️", n: "Gear", k: "vault cog machine engineering tech settings" },
    { e: "🔧", n: "Wrench", k: "tool repair craft workshop fix" },
    { e: "🛠️", n: "Hammer and Wrench", k: "tools repair build workshop craft" },
    { e: "🧭", n: "Compass", k: "travel navigate explore wasteland direction map" },
    { e: "🗺️", n: "World Map", k: "map travel atlas route explore location" },
    { e: "📍", n: "Round Pin", k: "location place marker waypoint" },
    { e: "🏔️", n: "Mountain", k: "hike outdoors nature summit alpine travel" },
    { e: "⛰️", n: "Mountain Peak", k: "hike climb trail outdoors" },
    { e: "🏕️", n: "Camping", k: "camp tent outdoors wasteland survival bivouac" },
    { e: "⛺", n: "Tent", k: "camp outdoors hike shelter" },
    { e: "🔥", n: "Fire", k: "campfire flame streak warm survival ember" },
    { e: "🌲", n: "Evergreen Tree", k: "forest woods nature pine outdoors" },
    { e: "🌿", n: "Herb", k: "plant leaf nature garden green wellness" },
    { e: "🌵", n: "Cactus", k: "desert mojave vegas wasteland dry plant" },
    { e: "🏜️", n: "Desert", k: "mojave wasteland sand dunes vegas arid" },
    { e: "🌋", n: "Volcano", k: "eruption lava ash mountain" },
    { e: "🏖️", n: "Beach", k: "vacation coast ocean sand travel" },
    { e: "🌊", n: "Water Wave", k: "ocean sea surf water coast" },
    { e: "🍂", n: "Fallen Leaf", k: "autumn fall season nature" },
    { e: "🌸", n: "Cherry Blossom", k: "spring flower pink nature" },
    { e: "🌻", n: "Sunflower", k: "flower yellow summer garden" },

    // Transport & Adventure
    { e: "✈️", n: "Airplane", k: "travel flight trip vacation airport" },
    { e: "🚗", n: "Automobile", k: "car road trip drive vehicle" },
    { e: "🚙", n: "SUV", k: "car drive road trip overland" },
    { e: "🛵", n: "Motor Scooter", k: "ride moped travel" },
    { e: "🏍️", n: "Motorcycle", k: "bike ride road highway" },
    { e: "🚲", n: "Bicycle", k: "bike cycle ride fitness trail" },
    { e: "🚂", n: "Locomotive", k: "train rail travel tracks" },
    { e: "⛵", n: "Sailboat", k: "boat sail sea water travel" },
    { e: "🚀", n: "Rocket", k: "space launch project sci-fi repconn" },
    { e: "🛰️", n: "Satellite", k: "space orbit radio signal comms" },
    { e: "🎒", n: "Backpack", k: "pack hike travel gear loadout adventure" },
    { e: "🧳", n: "Luggage", k: "suitcase trip travel vacation" },
    { e: "🥾", n: "Hiking Boot", k: "walk trail boots hike trek" },

    // Work, Tech & Gear
    { e: "💼", n: "Briefcase", k: "work job office career business" },
    { e: "💻", n: "Laptop", k: "code programming computer terminal tech" },
    { e: "🖥️", n: "Desktop Computer", k: "pc terminal monitor tech desk" },
    { e: "⌨️", n: "Keyboard", k: "type code writing terminal" },
    { e: "📟", n: "Pager", k: "pipboy retro terminal radio gadget" },
    { e: "📻", n: "Radio", k: "music broadcast wasteland signal audio" },
    { e: "🔋", n: "Battery", k: "power energy charge cell fusion" },
    { e: "🔌", n: "Electric Plug", k: "power electricity cable" },
    { e: "⚡", n: "High Voltage", k: "lightning energy power shock fast" },
    { e: "💡", n: "Light Bulb", k: "idea brainstorm insight spark" },
    { e: "🔬", n: "Microscope", k: "science lab research study" },
    { e: "🔭", n: "Telescope", k: "astronomy stars space sky" },
    { e: "🛡️", n: "Shield", k: "vault armor guard defense security" },
    { e: "🔒", n: "Locked", k: "private secret vault lock secure" },
    { e: "🔑", n: "Key", k: "unlock secret vault access" },
    { e: "🗝️", n: "Old Key", k: "antique vintage secret lock" },
    { e: "📦", n: "Package", k: "box supply crate loot inventory" },
    { e: "🧰", n: "Toolbox", k: "tools repair workshop hardware" },
    { e: "🔦", n: "Flashlight", k: "light torch explore cave dark" },
    { e: "🕯️", n: "Candle", k: "light flame calm evening cozy" },
    { e: "💰", n: "Money Bag", k: "finance budget caps wealth" },
    { e: "🪙", n: "Coin", k: "caps money currency finance savings" },
    { e: "📈", n: "Chart Increasing", k: "growth finance stats progress goals" },
    { e: "🎯", n: "Bullseye", k: "goal target focus habit aim" },

    // Health, Mind, Fitness & Spirit
    { e: "❤️", n: "Red Heart", k: "love relationship family favorite" },
    { e: "💙", n: "Blue Heart", k: "love vault calm blue" },
    { e: "💚", n: "Green Heart", k: "love phosphor green health" },
    { e: "💛", n: "Yellow Heart", k: "love amber gold happy" },
    { e: "💜", n: "Purple Heart", k: "love calm violet" },
    { e: "🧡", n: "Orange Heart", k: "love warm orange" },
    { e: "🧠", n: "Brain", k: "mind thoughts psychology learning study mental" },
    { e: "🧘", n: "Person in Lotus Position", k: "meditate mindfulness calm yoga zen" },
    { e: "🙏", n: "Folded Hands", k: "gratitude thankful prayer reflection" },
    { e: "🏋️", n: "Person Lifting Weights", k: "fitness gym workout strength training" },
    { e: "🏃", n: "Person Running", k: "run cardio jog fitness marathon" },
    { e: "🚶", n: "Person Walking", k: "walk stroll daily steps hike" },
    { e: "💊", n: "Pill", k: "health medicine stimpak wellness habit" },
    { e: "🩹", n: "Adhesive Bandage", k: "heal recovery health stimpak" },
    { e: "🩺", n: "Stethoscope", k: "health doctor medical wellness" },
    { e: "😴", n: "Sleeping Face", k: "sleep rest dream night recovery" },
    { e: "💭", n: "Thought Balloon", k: "dream idea thinking reflection" },
    { e: "✨", n: "Sparkles", k: "magic special highlight shine" },
    { e: "🌟", n: "Glowing Star", k: "star favorite milestone goal best" },
    { e: "⭐", n: "Star", k: "star favorite rating highlight" },
    { e: "🏆", n: "Trophy", k: "win achievement reward goal milestone" },
    { e: "🎖️", n: "Military Medal", k: "badge honor streak achievement vault" },
    { e: "💀", n: "Skull", k: "dead bone fallout metal dark gothic" },

    // Home, People & Pets
    { e: "🏡", n: "House with Garden", k: "home family settlement sanctuary base" },
    { e: "🏠", n: "House", k: "home base shelter dwelling" },
    { e: "🏢", n: "Office Building", k: "city work tower urban" },
    { e: "🏚️", n: "Derelict House", k: "ruin wasteland abandoned old" },
    { e: "👨‍👩‍👧‍👦", n: "Family", k: "kids parents relatives home love" },
    { e: "👥", n: "People", k: "friends group team social community" },
    { e: "👶", n: "Baby", k: "kids parenting child family" },
    { e: "🐕", n: "Dog", k: "dogmeat pet hound puppy companion" },
    { e: "🐶", n: "Dog Face", k: "dogmeat pet puppy animal" },
    { e: "🐈", n: "Cat", k: "pet kitty feline companion" },
    { e: "🐱", n: "Cat Face", k: "pet kitty meow" },
    { e: "🐺", n: "Wolf", k: "lone wanderer wild animal pack" },
    { e: "🦅", n: "Eagle", k: "bird fly freedom wildlife" },
    { e: "🦉", n: "Owl", k: "night bird wise wildlife" },
    { e: "🐴", n: "Horse Face", k: "ride ranch animal trail" },
    { e: "🦋", n: "Butterfly", k: "nature insect change growth" },
    { e: "🐾", n: "Paw Prints", k: "pet dog cat trail wildlife track" },

    // Food & Drink
    { e: "☕", n: "Hot Beverage", k: "coffee tea morning cafe brew" },
    { e: "🍵", n: "Teacup", k: "tea matcha calm morning drink" },
    { e: "🥤", n: "Cup with Straw", k: "soda nuka cola drink beverage" },
    { e: "🍺", n: "Beer Mug", k: "beer drink pub craft brew" },
    { e: "🍷", n: "Wine Glass", k: "wine drink dinner evening" },
    { e: "🍳", n: "Cooking", k: "breakfast food eggs kitchen meal" },
    { e: "🍲", n: "Pot of Food", k: "stew soup dinner cooking recipe" },
    { e: "🍜", n: "Steaming Bowl", k: "ramen noodles soup food dinner" },
    { e: "🍕", n: "Pizza", k: "food meal dinner slice" },
    { e: "🍔", n: "Hamburger", k: "food burger meal diner" },
    { e: "🍰", n: "Shortcake", k: "dessert sweet birthday cake" },
    { e: "🍎", n: "Red Apple", k: "fruit healthy food snack" },
    { e: "🥑", n: "Avocado", k: "food healthy green meal" },
    { e: "🥫", n: "Canned Food", k: "ration pantry supply survival food" },

    // Creative, Media & Hobbies
    { e: "🎨", n: "Artist Palette", k: "art paint draw design creative" },
    { e: "🖌️", n: "Paintbrush", k: "art paint draw sketch craft" },
    { e: "📷", n: "Camera", k: "photo photography picture memories" },
    { e: "📸", n: "Camera with Flash", k: "photo snap picture travel" },
    { e: "🎬", n: "Clapper Board", k: "movie film video cinema" },
    { e: "🎥", n: "Movie Camera", k: "film video cinema record" },
    { e: "🎵", n: "Musical Note", k: "music song audio playlist radio" },
    { e: "🎶", n: "Musical Notes", k: "music song melody soundtrack" },
    { e: "🎸", n: "Guitar", k: "music instrument band rock" },
    { e: "🎹", n: "Musical Keyboard", k: "piano music synth keys" },
    { e: "🎧", n: "Headphone", k: "music podcast audio listen" },
    { e: "🎮", n: "Video Game", k: "gaming play controller retro fallout" },
    { e: "🎲", n: "Game Die", k: "boardgame rpg tabletop dnd chance" },
    { e: "♟️", n: "Chess Pawn", k: "chess strategy game board" },
    { e: "🧩", n: "Puzzle Piece", k: "puzzle hobby problem logic" },
    { e: "🧵", n: "Thread", k: "craft sew leather stitch hobby" },
    { e: "🌱", n: "Seedling", k: "plant garden grow habit sprout" },
    { e: "🎣", n: "Fishing Pole", k: "fish lake river outdoors hobby" },
    { e: "⛳", n: "Flag in Hole", k: "golf sport outdoors" },
    { e: "⚽", n: "Soccer Ball", k: "sport game play fitness" },
    { e: "🏀", n: "Basketball", k: "sport game play fitness" },
    { e: "🏈", n: "American Football", k: "sport game play" },
    { e: "⚾", n: "Baseball", k: "sport game play" },

    // Weather, Time & Sky
    { e: "☀️", n: "Sun", k: "sunny weather bright day morning" },
    { e: "🌙", n: "Crescent Moon", k: "moon night evening sleep dream" },
    { e: "🌕", n: "Full Moon", k: "moon lunar night phase" },
    { e: "🌤️", n: "Sun Behind Cloud", k: "weather clouds partly sunny" },
    { e: "🌧️", n: "Cloud with Rain", k: "rain weather storm wet" },
    { e: "⛈️", n: "Cloud with Lightning", k: "storm radstorm thunder weather" },
    { e: "❄️", n: "Snowflake", k: "winter snow cold weather" },
    { e: "🌈", n: "Rainbow", k: "hope color sky weather" },
    { e: "🌅", n: "Sunrise", k: "morning dawn sky start" },
    { e: "🌇", n: "Sunset", k: "evening dusk sky horizon" },
    { e: "🌌", n: "Milky Way", k: "night stars space galaxy sky" },
    { e: "⏳", n: "Hourglass", k: "time countdown wait history" },
    { e: "⏰", n: "Alarm Clock", k: "time morning schedule reminder" },
    { e: "📅", n: "Calendar", k: "date plan schedule day" },

    // Moods & Faces
    { e: "😊", n: "Smiling Face", k: "happy mood joy positive grin" },
    { e: "😄", n: "Grinning Face", k: "happy smile excited joy" },
    { e: "😌", n: "Relieved Face", k: "calm peaceful relaxed mood" },
    { e: "🤔", n: "Thinking Face", k: "thought wonder ponder question" },
    { e: "😎", n: "Smiling with Sunglasses", k: "cool awesome shades confident" },
    { e: "🥳", n: "Partying Face", k: "celebrate birthday party fun" },
    { e: "😢", n: "Crying Face", k: "sad mood tear grief" },
    { e: "😤", n: "Triumph Face", k: "vent anger frustrated stress" },
    { e: "🤯", n: "Exploding Head", k: "mindblown shock wild idea" },
    { e: "🥰", n: "Smiling with Hearts", k: "love happy warm affectionate" },
    { e: "👍", n: "Thumbs Up", k: "good ok vault boy approve like" },
    { e: "✌️", n: "Victory Hand", k: "peace win cool" },
    { e: "🤝", n: "Handshake", k: "alliance deal agreement friend" },
    { e: "👋", n: "Waving Hand", k: "hello hi bye welcome" },

    // Misc Symbols
    { e: "💎", n: "Gem Stone", k: "diamond rare value treasure" },
    { e: "🔮", n: "Crystal Ball", k: "future magic tarot mystery" },
    { e: "🚩", n: "Triangular Flag", k: "flag milestone marker goal" },
    { e: "🏷️", n: "Label", k: "tag category price index" },
    { e: "🔔", n: "Bell", k: "alert reminder notification chime" },
    { e: "📣", n: "Megaphone", k: "announce news broadcast" },
    { e: "💬", n: "Speech Balloon", k: "chat quote dialogue talk" },
    { e: "❓", n: "Question Mark", k: "question curiosity unknown mystery" },
    { e: "⚠️", n: "Warning", k: "alert caution hazard danger" },
    { e: "♾️", n: "Infinity", k: "forever endless loop" }
];

function search(query) {
    var trimmed = (query || "").trim().toLowerCase();
    if (trimmed.length === 0)
        return EMOJIS;

    var tokens = trimmed.split(/\s+/);
    var out = [];
    for (var i = 0; i < EMOJIS.length; ++i) {
        var item = EMOJIS[i];
        var hay = (item.n + " " + item.k + " " + item.e).toLowerCase();
        var match = true;
        for (var t = 0; t < tokens.length; ++t) {
            if (hay.indexOf(tokens[t]) === -1) {
                match = false;
                break;
            }
        }
        if (match)
            out.push(item);
    }
    return out;
}
