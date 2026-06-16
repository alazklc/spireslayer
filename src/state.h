#ifndef STATE_H
#define STATE_H

#define MAX_LINE_LENGTH 1024

/* --- Data Structures --- */

/**
 * @struct Card
 * @brief Represents a card entity in the persistent state.
 *
 * Aggregates base and upgraded counts under one entry, mapping directly to
 * the specification. This avoids a proliferation of separate entries and makes
 * operations like total count a simple addition.
 */
typedef struct {
    char *name;             /**< Dynamically allocated name string */
    int base_count;         /**< Number of base copies in the deck */
    int upgraded_count;     /**< Number of upgraded copies in the deck */
    int is_exhaust;         /**< Boolean flag: 1 if this card name is globally tagged as exhaust */
} Card;

/**
 * @struct Relic
 * @brief Represents a relic entity in the persistent state.
 *
 * Uses set semantics. Only the name is needed because quantities are not tracked 
 * (each relic is unique).
 */
typedef struct {
    char *name;             /**< Dynamically allocated name string */
} Relic;

/**
 * @struct Potion
 * @brief Represents a potion entity in the persistent state.
 *
 * Tracks the quantity of a specific potion name. Belt capacity is enforced elsewhere.
 */
typedef struct {
    char *name;             /**< Dynamically allocated name string */
    int count;              /**< Number of copies held in the belt */
} Potion;

/**
 * @struct Enemy
 * @brief Represents an enemy and its codex entries.
 *
 * Tracks the per-enemy defeated tallies and contains distinct arrays for its
 * typed effectiveness counters, matching the specification's requirements.
 */
typedef struct {
    char *name;             /**< Dynamically allocated enemy name string */
    int defeated;           /**< Tally of how many times this enemy has been defeated */
    
    char **eff_cards;       /**< Dynamic array of strings mapping to effective cards */
    int eff_cards_count;
    int eff_cards_capacity;
    
    char **eff_relics;      /**< Dynamic array of strings mapping to effective relics */
    int eff_relics_count;
    int eff_relics_capacity;
    
    char **eff_potions;     /**< Dynamic array of strings mapping to effective potions */
    int eff_potions_count;
    int eff_potions_capacity;
} Enemy;

/**
 * @struct GameState
 * @brief Contains all scalar fields of the interpreter's internal state.
 */
typedef struct {
    int gold;               /**< Accumulated gold total */
    int current_hp;         /**< Current health points */
    int max_hp;             /**< Maximum potential health points */
    int floor;              /**< Current floor number incrementing upon room entry */
    char current_room[16];  /**< Statically sized buffer for the current room type string */
} GameState;

/**
 * @struct SpireStateExt
 * @brief External game state holding unbounded dynamic arrays for tracking collections.
 */
typedef struct {
    Card *cards;            /**< Collection of cards */
    int cards_count;
    int cards_capacity;

    Relic *relics;          /**< Collection of specific relics */
    int relics_count;
    int relics_capacity;

    Potion *potions;        /**< Collection tracking specific potions */
    int potions_count;
    int potions_capacity;
    int total_potions;      /**< Tracks absolute sum of all potions against a hard cap of 3 */

    Enemy *enemies;         /**< Collection of enemies encountered */
    int enemies_count;
    int enemies_capacity;
} SpireStateExt;

/* --- Initialization and Cleanup --- */

/**
 * @brief Initializes the core interpreter states.
 * 
 * Sets baseline initial integer stats and zeroes out internal dynamic collection trackers.
 */
void init_game_state(GameState *state);

/**
 * @brief Properly releases all allocated pointers tracking state collections, preventing memory leaks.
 */
void free_game_state(GameState *state);

/* --- Lookup & Retreival API --- */

/**
 * @brief Searches the card repository for an exact string match.
 * @return Returns array index or -1 if not found.
 */
int find_card(GameState *state, const char *name);

/**
 * @brief Returns an internal card entity, instantiating it if it doesn't exist yet.
 */
Card *get_or_create_card(GameState *state, const char *name);

/**
 * @brief Searches the relic repository for an exact string match.
 * @return Returns array index or -1 if not found.
 */
int find_relic_index(GameState *state, const char *name);

/**
 * @brief Searches the potion repository for an exact string match.
 * @return Returns array index or -1 if not found.
 */
int find_potion_index(GameState *state, const char *name);

/**
 * @brief Searches the enemy repository for an exact string match.
 * @return Returns array index or -1 if not found.
 */
int find_enemy_index(GameState *state, const char *name);

/**
 * @brief Returns an internal enemy abstract struct, instantiating it if it doesn't exist yet.
 */
Enemy *get_or_create_enemy(GameState *state, const char *name);

/* Expose global array pointers to other localized modules */
extern SpireStateExt ext;

#endif /* STATE_H */
