#define _POSIX_C_SOURCE 200809L
#include "commands.h"
#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * handle_gain_commands
 * Processes commands related to the player receiving resources, stats, or items
 * for free (e.g., gold, max hp, cards, relics, potions).
 * Returns 1 if a command was successfully matched and processed, 0 otherwise.
 */
int handle_gain_commands(GameState *state, const char *line) {
  const char *p;
  char target_name[1024];
  int int_val = 0;

  // Reset pointer 'p' to the beginning of the line for each command check.
  // The parsing functions (match_keyword, parse_positive_integer, etc.) advance
  // 'p' as they successfully read tokens.
  p = line;

  // Check for pattern: "Ironclad gains [X] gold"
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "gains") &&
      parse_positive_integer(&p, &int_val) && match_keyword(&p, "gold") &&
      *p == '\0') { // Ensure end of string is reached (no trailing garbage)
    state->gold += int_val; // Update player's gold state
    printf("Gold obtained\n");
    return 1;
  }

  p = line;
  // Check for pattern: "Ironclad gains [X] max hp"
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "gains") &&
      parse_positive_integer(&p, &int_val) && match_keyword(&p, "max") &&
      match_keyword(&p, "hp") && *p == '\0') {
    state->max_hp += int_val; // Permanently increase max health capacity
    printf("Max health increased to %d\n", state->max_hp);
    return 1;
  }

  p = line;
  // Check for pattern: "Ironclad gains card [Name]"
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "gains") &&
      match_keyword(&p, "card") && parse_name(&p, target_name) && *p == '\0') {
    // get_or_create_card will fetch the existing card entry or allocate a new
    // one if unseen
    Card *card = get_or_create_card(state, target_name);
    card->base_count++; // Add one basic (un-upgraded) copy to the deck
    printf("Card added: %s\n", target_name);
    return 1;
  }

  // ---------------------------------------------------------
  // GAIN RELIC
  // Edge Case: Relics use strict set semantics. If the player
  // already has the relic, we print a specific message and do
  // not add duplicates or waste memory.
  // ---------------------------------------------------------
  p = line;
  // Check for pattern: "Ironclad gains relic [Name]"
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "gains") &&
      match_keyword(&p, "relic") && parse_name(&p, target_name) && *p == '\0') {
    if (find_relic_index(state, target_name) != -1) {
      // Relic already exists in inventory
      printf("Already has relic: %s\n", target_name);
    } else {
      // Dynamic array resizing logic: if the array is full, double its capacity
      if (ext.relics_count == ext.relics_capacity) {
        // Initialize capacity to 8 if it's currently 0
        ext.relics_capacity =
            ext.relics_capacity == 0 ? 8 : ext.relics_capacity * 2;
        ext.relics = realloc(ext.relics, ext.relics_capacity * sizeof(Relic));
      }
      // Allocate and copy the string to ensure it persists in the struct
      ext.relics[ext.relics_count].name = strdup(target_name);
      ext.relics_count++; // Increment the tracking counter
      printf("Relic obtained: %s\n", target_name);
    }
    return 1;
  }

  // ---------------------------------------------------------
  // GAIN POTION
  // Edge Case: the potion belt has a hard capacity limitation of 3.
  // We must explicitly guard against overflow without modifying state.
  // ---------------------------------------------------------
  p = line;
  // Check for pattern: "Ironclad gains potion [Name]"
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "gains") &&
      match_keyword(&p, "potion") && parse_name(&p, target_name) &&
      *p == '\0') {
    if (ext.total_potions >= 3) {
      // Strict capacity check enforcement
      printf("Potion belt is full\n");
    } else {
      int current_idx = find_potion_index(state, target_name);
      if (current_idx != -1) {
        // Potion type already exists, just increase its stack size
        ext.potions[current_idx].count++;
      } else {
        // New potion type: check array capacity and reallocate if necessary
        if (ext.potions_count == ext.potions_capacity) {
          ext.potions_capacity =
              ext.potions_capacity == 0 ? 8 : ext.potions_capacity * 2;
          ext.potions =
              realloc(ext.potions, ext.potions_capacity * sizeof(Potion));
        }
        // Initialize new potion entry
        ext.potions[ext.potions_count].name = strdup(target_name);
        ext.potions[ext.potions_count].count = 1;
        ext.potions_count++; // Increment distinct potion types
      }
      ext.total_potions++; // Increment overall potion slots used
      printf("Potion obtained: %s\n", target_name);
    }
    return 1;
  }
  return 0; // No valid gain command matched
}

/*
 * handle_shop_commands
 * Processes economic transactions where the player exchanges gold for items,
 * or sells items to gain gold. Handles verification of resources before
 * transactions.
 */
int handle_shop_commands(GameState *state, const char *line) {
  const char *p;
  char target_name[1024];
  int price_val = 0;

  p = line;
  // Check for pattern: "Ironclad buys card [Name] for [X] gold"
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "buys") &&
      match_keyword(&p, "card") && parse_name(&p, target_name) &&
      match_keyword(&p, "for") && parse_positive_integer(&p, &price_val) &&
      match_keyword(&p, "gold") && *p == '\0') {
    // Validate affordability before applying any state changes
    if (state->gold < price_val) {
      printf("Not enough gold\n");
      return 1;
    }
    // Deduct cost and apply the item
    state->gold -= price_val;
    Card *card = get_or_create_card(state, target_name);
    card->base_count++;
    printf("Card added: %s\n", target_name);
    return 1;
  }

  // ---------------------------------------------------------
  // BUY RELIC
  // Edge Case Evaluation Order: First verify if gold is sufficient.
  // THEN verify item constraints (like duplicate relics). Gold should
  // never be deducted if the item constraint fails.
  // ---------------------------------------------------------
  p = line;
  // Check for pattern: "Ironclad buys relic [Name] for [X] gold"
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "buys") &&
      match_keyword(&p, "relic") && parse_name(&p, target_name) &&
      match_keyword(&p, "for") && parse_positive_integer(&p, &price_val) &&
      match_keyword(&p, "gold") && *p == '\0') {

    // Evaluation 1: Evaluate structural resource limit
    if (state->gold < price_val) {
      printf("Not enough gold\n");
      return 1;
    }

    // Evaluation 2: Check entity constraint rule
    if (find_relic_index(state, target_name) != -1) {
      printf("Already has relic: %s\n", target_name);
    } else {
      // Evaluation 3: Deduction & state modification only if both checks pass
      state->gold -= price_val;
      // Handle dynamic array sizing for relics
      if (ext.relics_count == ext.relics_capacity) {
        ext.relics_capacity =
            ext.relics_capacity == 0 ? 8 : ext.relics_capacity * 2;
        ext.relics = realloc(ext.relics, ext.relics_capacity * sizeof(Relic));
      }
      ext.relics[ext.relics_count].name = strdup(target_name);
      ext.relics_count++;
      printf("Relic obtained: %s\n", target_name);
    }
    return 1;
  }

  // ---------------------------------------------------------
  // BUY POTION
  // Evaluation order is equally critical here: Gold check occurs
  // before checking if the potion belt is full.
  // ---------------------------------------------------------
  p = line;
  // Check for pattern: "Ironclad buys potion [Name] for [X] gold"
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "buys") &&
      match_keyword(&p, "potion") && parse_name(&p, target_name) &&
      match_keyword(&p, "for") && parse_positive_integer(&p, &price_val) &&
      match_keyword(&p, "gold") && *p == '\0') {
    // Check gold requirement first
    if (state->gold < price_val) {
      printf("Not enough gold\n");
      return 1;
    }
    // Check inventory capacity second
    if (ext.total_potions >= 3) {
      printf("Potion belt is full\n");
    } else {
      // Apply transaction
      state->gold -= price_val;
      int act_idx = find_potion_index(state, target_name);
      if (act_idx != -1) {
        ext.potions[act_idx].count++; // Increment existing
      } else {
        // Expand array if needed and add new type
        if (ext.potions_count == ext.potions_capacity) {
          ext.potions_capacity =
              ext.potions_capacity == 0 ? 8 : ext.potions_capacity * 2;
          ext.potions =
              realloc(ext.potions, ext.potions_capacity * sizeof(Potion));
        }
        ext.potions[ext.potions_count].name = strdup(target_name);
        ext.potions[ext.potions_count].count = 1;
        ext.potions_count++;
      }
      ext.total_potions++;
      printf("Potion obtained: %s\n", target_name);
    }
    return 1;
  }

  p = line;
  // Check for selling pattern which can apply to multiple item types
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "sells")) {
    const char *class_type = NULL;
    int flags_upgraded =
        0; // Boolean flag to track if we are selling the upgraded variant

    // Determine the exact entity class being sold
    if (match_keyword(&p, "card"))
      class_type = "card";
    else if (match_keyword(&p, "upgraded") && match_keyword(&p, "card")) {
      class_type = "card";
      flags_upgraded = 1;
    } else if (match_keyword(&p, "potion"))
      class_type = "potion";

    // If an entity class was identified, parse its name and sale value
    if (class_type && parse_name(&p, target_name) && match_keyword(&p, "for") &&
        parse_positive_integer(&p, &price_val) && match_keyword(&p, "gold") &&
        *p == '\0') {

      // Selling logic for Cards
      if (strcmp(class_type, "card") == 0) {
        int index = find_card(state, target_name);
        // Ensure card exists and player possesses the correct variant (base vs
        // upgraded)
        if (index != -1 &&
            (!flags_upgraded ? ext.cards[index].base_count > 0
                             : ext.cards[index].upgraded_count > 0)) {
          // Decrement the appropriate counter
          if (!flags_upgraded)
            ext.cards[index].base_count--;
          else
            ext.cards[index].upgraded_count--;

          state->gold += price_val; // Reward the player
          printf("%s sold: %s\n", flags_upgraded ? "Upgraded card" : "Card",
                 target_name);
        } else {
          printf("%s not found: %s\n",
                 flags_upgraded ? "Upgraded card" : "Card", target_name);
        }

        // Selling logic for Potions
      } else if (strcmp(class_type, "potion") == 0) {
        int index = find_potion_index(state, target_name);
        // Ensure player possesses at least 1 of the potion
        if (index != -1 && ext.potions[index].count > 0) {
          ext.potions[index].count--; // Decrement specific potion stack
          ext.total_potions--;        // Decrement global belt count
          state->gold += price_val;   // Reward the player
          printf("Potion sold: %s\n", target_name);
        } else {
          printf("Potion not found: %s\n", target_name);
        }
      }
      return 1;
    }
  }
  return 0; // No valid shop command matched
}

/*
 * handle_card_management
 * Responsible for operations that mutate the state of the player's deck
 * outside of gaining/buying. Includes trashing cards, upgrading them,
 * and modifying their properties (like adding Exhaust).
 */
int handle_card_management(GameState *state, const char *line) {
  const char *p;
  char target_name[1024];

  p = line;
  // Pattern: "Ironclad removes card [Name]"
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "removes") &&
      match_keyword(&p, "card") && parse_name(&p, target_name) && *p == '\0') {
    int index = find_card(state, target_name);
    // Remove one copy of the base card if it exists
    if (index != -1 && ext.cards[index].base_count > 0) {
      ext.cards[index].base_count--;
      printf("Card removed: %s\n", target_name);
    } else {
      printf("Card not found: %s\n", target_name);
    }
    return 1;
  }

  p = line;
  // Pattern: "Ironclad removes upgraded card [Name]"
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "removes") &&
      match_keyword(&p, "upgraded") && match_keyword(&p, "card") &&
      parse_name(&p, target_name) && *p == '\0') {
    int index = find_card(state, target_name);
    // Remove one copy of the upgraded card if it exists
    if (index != -1 && ext.cards[index].upgraded_count > 0) {
      ext.cards[index].upgraded_count--;
      printf("Upgraded card removed: %s\n", target_name);
    } else {
      printf("Upgraded card not found: %s\n", target_name);
    }
    return 1;
  }

  p = line;
  // Pattern: "Ironclad upgrades card [Name]"
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "upgrades") &&
      match_keyword(&p, "card") && parse_name(&p, target_name) && *p == '\0') {
    int index = find_card(state, target_name);
    // Converting a base card to an upgraded card
    if (index != -1 && ext.cards[index].base_count > 0) {
      ext.cards[index].base_count--;
      ext.cards[index].upgraded_count++;
      printf("Card upgraded: %s\n", target_name);
    } else {
      printf("Card not found: %s\n", target_name);
    }
    return 1;
  }

  p = line;
  // Pattern: "Ironclad marks card [Name] as exhaust"
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "marks") &&
      match_keyword(&p, "card") && parse_name(&p, target_name) &&
      match_keyword(&p, "as") && match_keyword(&p, "exhaust") && *p == '\0') {
    Card *card = get_or_create_card(state, target_name);
    // Check flag to prevent redundant marking
    if (card->is_exhaust) {
      printf("Card already exhausts: %s\n", target_name);
    } else {
      card->is_exhaust = 1; // Flip the exhaust boolean flag
      printf("Card marked as exhaust: %s\n", target_name);
    }
    return 1;
  }
  return 0; // No valid card management command matched
}

/*
 * handle_combat_and_interaction
 * Manages entering rooms, defeating enemies, processing damage/healing,
 * managing potions (discarding), and expanding the player's knowledge codex.
 */
int handle_combat_and_interaction(GameState *state, const char *line) {
  const char *p;
  char target_name[1024];
  char counter_name[1024];
  int numeric_val = 0;

  p = line;
  // Pattern: "Ironclad enters [Room Type] room"
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "enters")) {
    char matched_room[32];
    int has_room = 0;
    // Pre-defined array of acceptable room types
    const char *legal_rooms[] = {"Monster",  "Elite", "Rest", "Shop",
                                 "Treasure", "Event", "Boss"};
    // Iterate through dictionary to find a valid match
    for (int i = 0; i < 7; i++) {
      if (match_keyword(&p, legal_rooms[i])) {
        strcpy(matched_room, legal_rooms[i]);
        has_room = 1;
        break;
      }
    }
    // Finalize room transition if valid
    if (has_room && match_keyword(&p, "room") && *p == '\0') {
      strcpy(state->current_room, matched_room); // Update current location
      state->floor++; // Progress further into the spire
      printf("Entered %s room\n", matched_room);
      return 1;
    }
  }

  // ---------------------------------------------------------
  // COMBAT RESOLUTION
  // Combats evaluate victory conditions based on BOTH the enemy's codex entry
  // AND the Ironclad's current physical inventory availability across all
  // entities.
  // ---------------------------------------------------------
  p = line;
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "fights") &&
      parse_name(&p, target_name)) {
    int bounty_value = 0;
    // Parses optional bounty clauses sequentially (e.g. "... for 50 gold")
    int grants_bounty = match_keyword(&p, "for") &&
                        parse_positive_integer(&p, &bounty_value) &&
                        match_keyword(&p, "gold");

    if (*p == '\0') {
      int enemy_index = find_enemy_index(state, target_name);
      int secured_victory = 0; // Boolean flag representing if combat is won
      Enemy *enemy = NULL;

      if (enemy_index != -1) {
        enemy = &ext.enemies[enemy_index];

        // Scan for matching active variables across currently held deck logic.
        // A victory is secured if the player possesses AT LEAST ONE entity
        // that is marked effective against the targeted enemy in the codex.
        for (int i = 0; i < enemy->eff_cards_count; i++) {
          int c_idx = find_card(state, enemy->eff_cards[i]);
          if (c_idx != -1 && (ext.cards[c_idx].base_count > 0 ||
                              ext.cards[c_idx].upgraded_count > 0))
            secured_victory = 1; // Card found
        }
        for (int i = 0; i < enemy->eff_relics_count; i++) {
          if (find_relic_index(state, enemy->eff_relics[i]) != -1)
            secured_victory = 1; // Relic found
        }
        for (int i = 0; i < enemy->eff_potions_count; i++) {
          int p_idx = find_potion_index(state, enemy->eff_potions[i]);
          if (p_idx != -1 && ext.potions[p_idx].count > 0)
            secured_victory = 1; // Potion found
        }
      }

      if (secured_victory) {
        // Edge Case Handling: Post-combat potion consumption is guaranteed for
        // ALL individually effective active potions.
        for (int i = 0; i < enemy->eff_potions_count; i++) {
          int p_idx = find_potion_index(state, enemy->eff_potions[i]);
          if (p_idx != -1 && ext.potions[p_idx].count > 0) {
            ext.potions[p_idx].count--; // Consume potion
            ext.total_potions--;        // Free belt slot
          }
        }
        // Important Edge Case: Exhaustible card consumption.
        // We explicitly prefer deleting 'base' copies over 'upgraded' copies
        // to strictly follow the consumption specification rule.
        for (int i = 0; i < enemy->eff_cards_count; i++) {
          int c_idx = find_card(state, enemy->eff_cards[i]);
          if (c_idx != -1 && ext.cards[c_idx].is_exhaust) {
            if (ext.cards[c_idx].base_count > 0)
              ext.cards[c_idx].base_count--; // Delete base priority
            else if (ext.cards[c_idx].upgraded_count > 0)
              ext.cards[c_idx].upgraded_count--; // Delete upgraded fallback
          }
        }
        enemy->defeated++; // Track kill statistics

        // Grant the optional parsed bounty if it existed
        if (grants_bounty) {
          state->gold += bounty_value;
          printf("Ironclad defeats %s and gains %d gold\n", target_name,
                 bounty_value);
        } else {
          printf("Ironclad defeats %s\n", target_name);
        }
      } else {
        // Player lacked the necessary counters to win
        state->current_hp -= 15; // Apply fleeing penalty
        if (state->current_hp < 0)
          state->current_hp = 0; // Prevent negative HP values
        printf("Ironclad is outmatched and flees with %d hp remaining\n",
               state->current_hp);
      }
      return 1;
    }
  }

  p = line;
  // Pattern: "Ironclad learns [item_class] [counter_name] is effective against
  // [target_name]" This builds the player's 'Codex', establishing the rules of
  // combat.
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "learns")) {
    const char *item_class = NULL;
    // Determine the type of the countering entity
    if (match_keyword(&p, "card"))
      item_class = "card";
    else if (match_keyword(&p, "relic"))
      item_class = "relic";
    else if (match_keyword(&p, "potion"))
      item_class = "potion";

    // Finish parsing relation string
    if (item_class && parse_name(&p, counter_name) && match_keyword(&p, "is") &&
        match_keyword(&p, "effective") && match_keyword(&p, "against") &&
        parse_name(&p, target_name) && *p == '\0') {

      // Fetch enemy record from codex to append the weakness
      Enemy *enemy = get_or_create_enemy(state, target_name);

      // Flag to determine if this is a brand-new codex entry for correct print
      // output
      int original_entry_empty =
          (enemy->eff_cards_count == 0 && enemy->eff_relics_count == 0 &&
           enemy->eff_potions_count == 0);
      int is_already_noted = 0; // Prevent redundant weakness logging

      if (strcmp(item_class, "card") == 0) {
        // Check for existing notation
        for (int i = 0; i < enemy->eff_cards_count; i++)
          if (strcmp(enemy->eff_cards[i], counter_name) == 0)
            is_already_noted = 1;

        // Edge Case: Codex generation represents global knowledge memory
        // distinct from inventory state. It correctly ignores naturally
        // duplicate queries without mutating dynamically scaled capacities.
        if (!is_already_noted) {
          if (enemy->eff_cards_count == enemy->eff_cards_capacity) {
            enemy->eff_cards_capacity = enemy->eff_cards_capacity == 0
                                            ? 4
                                            : enemy->eff_cards_capacity * 2;
            enemy->eff_cards = realloc(
                enemy->eff_cards, enemy->eff_cards_capacity * sizeof(char *));
          }
          // Duplicate string to ensure the memory belongs to the enemy struct
          enemy->eff_cards[enemy->eff_cards_count++] = strdup(counter_name);
        }
      } else if (strcmp(item_class, "relic") == 0) {
        // Check for existing notation
        for (int i = 0; i < enemy->eff_relics_count; i++)
          if (strcmp(enemy->eff_relics[i], counter_name) == 0)
            is_already_noted = 1;

        if (!is_already_noted) {
          if (enemy->eff_relics_count == enemy->eff_relics_capacity) {
            enemy->eff_relics_capacity = enemy->eff_relics_capacity == 0
                                             ? 4
                                             : enemy->eff_relics_capacity * 2;
            enemy->eff_relics = realloc(
                enemy->eff_relics, enemy->eff_relics_capacity * sizeof(char *));
          }
          enemy->eff_relics[enemy->eff_relics_count++] = strdup(counter_name);
        }
      } else if (strcmp(item_class, "potion") == 0) {
        // Check for existing notation
        for (int i = 0; i < enemy->eff_potions_count; i++)
          if (strcmp(enemy->eff_potions[i], counter_name) == 0)
            is_already_noted = 1;

        if (!is_already_noted) {
          if (enemy->eff_potions_count == enemy->eff_potions_capacity) {
            enemy->eff_potions_capacity = enemy->eff_potions_capacity == 0
                                              ? 4
                                              : enemy->eff_potions_capacity * 2;
            enemy->eff_potions =
                realloc(enemy->eff_potions,
                        enemy->eff_potions_capacity * sizeof(char *));
          }
          enemy->eff_potions[enemy->eff_potions_count++] = strdup(counter_name);
        }
      }

      // Output appropriate message based on historical codex state
      if (original_entry_empty && !is_already_noted)
        printf("Codex entry created: %s\n", target_name);
      else if (!is_already_noted)
        printf("Codex entry updated: %s\n", target_name);
      else
        printf("Effectiveness already noted\n");

      return 1;
    }
  }

  p = line;
  // Pattern: "Ironclad heals [X] hp"
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "heals") &&
      parse_positive_integer(&p, &numeric_val) && match_keyword(&p, "hp") &&
      *p == '\0') {
    state->current_hp += numeric_val;
    // Bound health to maximum capacity constraint
    if (state->current_hp > state->max_hp)
      state->current_hp = state->max_hp;
    printf("Ironclad heals to %d\n", state->current_hp);
    return 1;
  }

  p = line;
  // Pattern: "Ironclad takes [X] damage"
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "takes") &&
      parse_positive_integer(&p, &numeric_val) && match_keyword(&p, "damage") &&
      *p == '\0') {
    state->current_hp -= numeric_val;
    // Bound health to zero minimum (prevents underflow)
    if (state->current_hp < 0)
      state->current_hp = 0;
    printf("Ironclad health drops to %d\n", state->current_hp);
    return 1;
  }

  p = line;
  // Pattern: "Ironclad discards potion [Name]"
  if (match_keyword(&p, "Ironclad") && match_keyword(&p, "discards") &&
      match_keyword(&p, "potion") && parse_name(&p, target_name) &&
      *p == '\0') {
    int index = find_potion_index(state, target_name);
    // Ensure potion is in belt before reducing count
    if (index != -1 && ext.potions[index].count > 0) {
      ext.potions[index].count--;
      ext.total_potions--;
      printf("Potion discarded: %s\n", target_name);
    } else {
      printf("Potion not found: %s\n", target_name);
    }
    return 1;
  }

  return 0; // No valid combat/interaction command matched
}

/*
 * handle_query_commands
 * Handles strictly read-only commands that allow the player to interrogate
 * the game state (e.g., checking gold, floor, lists of items).
 * Does not mutate `state` or `ext`.
 */
int handle_query_commands(GameState *state, const char *line) {
  const char *p;
  char lookup_name[1024];

  p = line;
  // Prints player's current gold total
  if (match_keyword(&p, "Total") && match_keyword(&p, "gold") &&
      match_keyword(&p, "?") && *p == '\0') {
    printf("%d\n", state->gold);
    return 1;
  }

  p = line;
  // Prints the floor depth the player has reached
  if (match_keyword(&p, "Floor") && match_keyword(&p, "?") && *p == '\0') {
    printf("%d\n", state->floor);
    return 1;
  }

  p = line;
  // Prints the current room type
  if (match_keyword(&p, "Where") && match_keyword(&p, "?") && *p == '\0') {
    printf("%s\n", state->current_room);
    return 1;
  }

  p = line;
  // Query total copies of a specific card name (base + upgraded)
  if (match_keyword(&p, "Total") && match_keyword(&p, "card") &&
      parse_name(&p, lookup_name) && match_keyword(&p, "?") && *p == '\0') {
    int index = find_card(state, lookup_name);
    if (index != -1)
      printf("%d\n",
             ext.cards[index].base_count + ext.cards[index].upgraded_count);
    else
      printf("0\n"); // Return zero if card is not in state
    return 1;
  }

  p = line;
  // Query total copies of an upgraded specific card name
  if (match_keyword(&p, "Total") && match_keyword(&p, "upgraded") &&
      match_keyword(&p, "card") && parse_name(&p, lookup_name) &&
      match_keyword(&p, "?") && *p == '\0') {
    int index = find_card(state, lookup_name);
    if (index != -1)
      printf("%d\n", ext.cards[index].upgraded_count);
    else
      printf("0\n");
    return 1;
  }

  p = line;
  // Query how many times a specific enemy has been defeated
  if (match_keyword(&p, "Defeated") && parse_name(&p, lookup_name) &&
      match_keyword(&p, "?") && *p == '\0') {
    int index = find_enemy_index(state, lookup_name);
    if (index != -1)
      printf("%d\n", ext.enemies[index].defeated);
    else
      printf("0\n");
    return 1;
  }

  p = line;
  // Print health string formatted as Current/Max
  if (match_keyword(&p, "Health") && match_keyword(&p, "?") && *p == '\0') {
    printf("%d/%d\n", state->current_hp, state->max_hp);
    return 1;
  }

  p = line;
  // Computes sum of all cards in the deck
  if (match_keyword(&p, "Deck") && match_keyword(&p, "size") &&
      match_keyword(&p, "?") && *p == '\0') {
    int total_size = 0;
    // Iterate over all globally known cards to count owned instances
    for (int i = 0; i < ext.cards_count; i++)
      total_size += ext.cards[i].base_count + ext.cards[i].upgraded_count;
    printf("%d\n", total_size);
    return 1;
  }

  // ---------------------------------------------------------
  // DECK PRINT QUERY
  // Prints the deck sorting by distinct logic rules: first
  // lexicographically, then base before upgraded. Uses a temporary
  // structural array holding counts, names, and explicit suffixes.
  // ---------------------------------------------------------
  p = line;
  if (match_keyword(&p, "Deck") && match_keyword(&p, "?") && *p == '\0') {
    int is_empty = 1;
    // Pre-scan to ignore ghost entries (cards with 0 copies but marked as
    // exhaust)
    for (int i = 0; i < ext.cards_count; i++) {
      if (ext.cards[i].base_count > 0 || ext.cards[i].upgraded_count > 0)
        is_empty = 0;
    }

    if (is_empty) {
      printf("None\n");
    } else {
      // Local struct wrapper to help sorting and formatting base vs upgraded
      // cards independently
      typedef struct {
        char *name;
        int count;
        int is_upgraded;
        int is_exhaust;
      } DeckEntry;

      // Allocating double size because base and upgraded counts split into
      // unique list items
      DeckEntry *sorting_array =
          malloc((ext.cards_count * 2) * sizeof(DeckEntry));
      int display_count = 0;

      // Unpack raw deck array into the format-ready layout
      for (int i = 0; i < ext.cards_count; i++) {
        // Inject base card representation
        if (ext.cards[i].base_count > 0) {
          sorting_array[display_count].name = ext.cards[i].name;
          sorting_array[display_count].count = ext.cards[i].base_count;
          sorting_array[display_count].is_upgraded = 0;
          sorting_array[display_count].is_exhaust = ext.cards[i].is_exhaust;
          display_count++;
        }
        // Inject upgraded card representation
        if (ext.cards[i].upgraded_count > 0) {
          sorting_array[display_count].name = ext.cards[i].name;
          sorting_array[display_count].count = ext.cards[i].upgraded_count;
          sorting_array[display_count].is_upgraded = 1;
          sorting_array[display_count].is_exhaust = ext.cards[i].is_exhaust;
          display_count++;
        }
      }

      // Perform a stable bubble sort enforcing primary/secondary sorting
      // criteria. Primary: Card Name (strcmp). Secondary: Base variants map to
      // index before Upgraded variants.
      for (int i = 0; i < display_count - 1; i++) {
        for (int j = i + 1; j < display_count; j++) {
          int string_compare =
              strcmp(sorting_array[i].name, sorting_array[j].name);
          if (string_compare > 0 ||
              (string_compare == 0 &&
               sorting_array[i].is_upgraded > sorting_array[j].is_upgraded)) {
            DeckEntry temp = sorting_array[i];
            sorting_array[i] = sorting_array[j];
            sorting_array[j] = temp;
          }
        }
      }

      // Format output string, appending '+' for upgraded and '*' for exhaust
      // properties
      for (int i = 0; i < display_count; i++) {
        printf("%d %s%s%s%s", sorting_array[i].count, sorting_array[i].name,
               sorting_array[i].is_upgraded ? "+" : "",
               sorting_array[i].is_exhaust ? "*" : "",
               i == display_count - 1 ? ""
                                      : ", "); // Append comma if not last item
      }
      printf("\n");
      free(sorting_array); // Clean up allocated array
    }
    return 1;
  }

  p = line;
  // Prints all currently owned relics, sorted alphabetically
  if (match_keyword(&p, "Relics") && match_keyword(&p, "?") && *p == '\0') {
    if (ext.relics_count == 0) {
      printf("None\n");
    } else {
      // Allocate an array of string pointers for sorting
      char **relic_names = malloc(ext.relics_count * sizeof(char *));
      for (int i = 0; i < ext.relics_count; i++)
        relic_names[i] = ext.relics[i].name;

      // Bubble sort strings alphabetically
      for (int i = 0; i < ext.relics_count - 1; i++) {
        for (int j = i + 1; j < ext.relics_count; j++) {
          if (strcmp(relic_names[i], relic_names[j]) > 0) {
            char *temp = relic_names[i];
            relic_names[i] = relic_names[j];
            relic_names[j] = temp;
          }
        }
      }
      // Print sorted list delimited by comma
      for (int i = 0; i < ext.relics_count; i++)
        printf("%s%s", relic_names[i], i == ext.relics_count - 1 ? "" : ", ");
      printf("\n");
      free(relic_names);
    }
    return 1;
  }

  p = line;
  // Prints all potions currently in the belt, sorted alphabetically
  if (match_keyword(&p, "Potions") && match_keyword(&p, "?") && *p == '\0') {
    int is_empty = 1;
    // Pre-scan to ignore potions with count 0
    for (int i = 0; i < ext.potions_count; i++)
      if (ext.potions[i].count > 0)
        is_empty = 0;

    if (is_empty) {
      printf("None\n");
    } else {
      // Create local wrapper array to map quantities directly to sorted names
      typedef struct {
        char *name;
        int count;
      } PotionEntry;
      PotionEntry *pot_array = malloc(ext.potions_count * sizeof(PotionEntry));
      int pot_displays = 0;

      // Copy active potions into our sortable array
      for (int i = 0; i < ext.potions_count; i++) {
        if (ext.potions[i].count > 0) {
          pot_array[pot_displays].name = ext.potions[i].name;
          pot_array[pot_displays].count = ext.potions[i].count;
          pot_displays++;
        }
      }

      // Lexicographically bubble sort
      for (int i = 0; i < pot_displays - 1; i++) {
        for (int j = i + 1; j < pot_displays; j++) {
          if (strcmp(pot_array[i].name, pot_array[j].name) > 0) {
            PotionEntry t = pot_array[i];
            pot_array[i] = pot_array[j];
            pot_array[j] = t;
          }
        }
      }

      // Print formatted output string
      for (int i = 0; i < pot_displays; i++)
        printf("%d %s%s", pot_array[i].count, pot_array[i].name,
               i == pot_displays - 1 ? "" : ", ");
      printf("\n");
      free(pot_array);
    }
    return 1;
  }

  p = line;
  // Query the codex: Returns what the player has learned is effective against
  // an enemy.
  if (match_keyword(&p, "What") && match_keyword(&p, "is") &&
      match_keyword(&p, "effective") && match_keyword(&p, "against") &&
      parse_name(&p, lookup_name) && match_keyword(&p, "?") && *p == '\0') {
    int index = find_enemy_index(state, lookup_name);
    // Check if enemy is completely undocumented
    if (index == -1 || (ext.enemies[index].eff_cards_count == 0 &&
                        ext.enemies[index].eff_relics_count == 0 &&
                        ext.enemies[index].eff_potions_count == 0)) {
      printf("No codex data for %s\n", lookup_name);
    } else {
      Enemy *enemy_record = &ext.enemies[index];
      // Total size needed to combine cards, relics, and potions into one list
      int total_attributes = enemy_record->eff_cards_count +
                             enemy_record->eff_relics_count +
                             enemy_record->eff_potions_count;
      // Allocate an array of strings to hold the fully formatted identifiers
      char **sortable_strings = malloc(total_attributes * sizeof(char *));
      int entry_index = 0;

      // Extract known effective cards and format as "card [name]"
      for (int i = 0; i < enemy_record->eff_cards_count; i++) {
        sortable_strings[entry_index] =
            malloc(strlen(enemy_record->eff_cards[i]) + 6);
        sprintf(sortable_strings[entry_index], "card %s",
                enemy_record->eff_cards[i]);
        entry_index++;
      }
      // Extract known effective relics and format as "relic [name]"
      for (int i = 0; i < enemy_record->eff_relics_count; i++) {
        sortable_strings[entry_index] =
            malloc(strlen(enemy_record->eff_relics[i]) + 7);
        sprintf(sortable_strings[entry_index], "relic %s",
                enemy_record->eff_relics[i]);
        entry_index++;
      }
      // Extract known effective potions and format as "potion [name]"
      for (int i = 0; i < enemy_record->eff_potions_count; i++) {
        sortable_strings[entry_index] =
            malloc(strlen(enemy_record->eff_potions[i]) + 8);
        sprintf(sortable_strings[entry_index], "potion %s",
                enemy_record->eff_potions[i]);
        entry_index++;
      }

      // Sort combined list alphabetically by the formatted strings
      for (int i = 0; i < entry_index - 1; i++) {
        for (int j = i + 1; j < entry_index; j++) {
          if (strcmp(sortable_strings[i], sortable_strings[j]) > 0) {
            char *temp = sortable_strings[i];
            sortable_strings[i] = sortable_strings[j];
            sortable_strings[j] = temp;
          }
        }
      }

      // Output sorted list and clean up the dynamically allocated string rows
      for (int i = 0; i < entry_index; i++) {
        printf("%s%s", sortable_strings[i], i == entry_index - 1 ? "" : ", ");
        free(sortable_strings[i]);
      }
      printf("\n");
      free(sortable_strings); // Clean up the overarching array
    }
    return 1;
  }

  p = line;
  // Prints all card names that have been marked as 'exhaust'
  if (match_keyword(&p, "Exhausts") && match_keyword(&p, "?") && *p == '\0') {
    int is_empty = 1;
    // Check if any card has the exhaust flag toggled
    for (int i = 0; i < ext.cards_count; i++)
      if (ext.cards[i].is_exhaust)
        is_empty = 0;

    if (is_empty) {
      printf("None\n");
    } else {
      // Allocate an array specifically for string pointers
      char **exhaust_strings = malloc(ext.cards_count * sizeof(char *));
      int exhaust_qty = 0;

      // Gather names
      for (int i = 0; i < ext.cards_count; i++) {
        if (ext.cards[i].is_exhaust)
          exhaust_strings[exhaust_qty++] = ext.cards[i].name;
      }

      // Lexicographically bubble sort
      for (int i = 0; i < exhaust_qty - 1; i++) {
        for (int j = i + 1; j < exhaust_qty; j++) {
          if (strcmp(exhaust_strings[i], exhaust_strings[j]) > 0) {
            char *t = exhaust_strings[i];
            exhaust_strings[i] = exhaust_strings[j];
            exhaust_strings[j] = t;
          }
        }
      }

      // Output comma-delimited list
      for (int i = 0; i < exhaust_qty; i++) {
        printf("%s%s", exhaust_strings[i], i == exhaust_qty - 1 ? "" : ", ");
      }
      printf("\n");
      free(exhaust_strings);
    }
    return 1;
  }

  return 0; // No valid query command matched
}