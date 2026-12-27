//! Living war: every number that decides how the war goes. They were set by running many simulated wars.
class WADE_LW_Settings
{
	//! Seconds of war per step while the mission runs, and while the time the server was off is made up for.
	static const float STEP = 10;
	static const float ABSENCE_STEP = 30;
	//! The most the war moves on while the server is off, however long that lasts.
	static const float ABSENCE_MAX = 28800;

	// movement, in meters per second
	static const float SPEED_ROAD = 1.3;
	static const float SPEED_OFF_ROAD = 0.8;

	// sides
	static const int ARMY_GROUPS = 10;
	static const int ARMY_MEN = 9;
	static const int INSURGENT_GROUPS = 20;
	static const int INSURGENT_MEN = 6;
	static const int CACHES = 5;
	static const int ARMY_POOL = 40;
	static const int INSURGENT_POOL = 40;
	static const int POOL_MAX = 80;

	// contact
	static const float SIGHT = 350;
	static const float KEEP_CONTACT = 500;
	static const float REPORT_RANGE = 800;
	//! Average seconds before two groups in sight of each other open fire.
	static const float NOTICE = 120;

	// fights
	//! Men one man puts out of action per minute, against a target in the open.
	static const float FIRE = 0.022;
	static const float ARMY_SKILL = 1.15;
	static const float INSURGENT_SKILL = 0.95;
	static const float COVER_DUG_IN = 1.8;
	static const float COVER_HALTED = 1.25;
	static const float COVER_AMBUSH = 2.2;
	//! Minutes of normal fire packed into the opening volley of an ambush.
	static const float AMBUSH_VOLLEY = 5;
	static const float AMMO_PER_MINUTE = 2.2;
	static const float MORALE_BREAK = 30;
	static const float MORALE_PER_LOSS = 75;
	static const float SLIP = 1200;

	// groups with real soldiers
	//! Meters from a place or stop at which real soldiers count as having arrived.
	static const float ARRIVED = 40;
	//! Meters of road ahead and behind in which a group's soldiers are looked for on their way.
	static const float TRACK_REACH = 250;

	// places
	static const float DIG_IN = 900;
	static const float CAPTURE = 900;
	static const float STOCK_MAX = 100;

	// supplies and men, per hour
	static const float BASE_STOCK = 45;
	static const float CACHE_STOCK = 9;
	static const float TOWN_STOCK = 1.5;
	static const float ARMY_RECRUITS = 4.2;
	static const float ARMY_RECRUITS_TOWN = 0.1;
	static const float INSURGENT_RECRUITS = 1.5;
	static const float INSURGENT_RECRUITS_TOWN = 0.13;
	static const float INSURGENT_RECRUITS_CACHE = 1.5;
	static const float MAN_COST = 2;
	static const float AMMO_COST = 0.05;
	static const float CARGO = 30;
	static const float REFORM = 4500;

	// caches
	static const float CACHE_FOUND = 0.012;
	static const float CACHE_FIND_RANGE = 1000;
	static const float CACHE_REBUILD = 72000;

	// commanders
	static const float ORDERS = 300;
	static const float REPORT_LIFE = 7200;
	static const float ATTACK_PAUSE = 3000;
	static const float ATTACK_ODDS = 1.4;
	static const float RALLY_LIMIT = 5400;
}
