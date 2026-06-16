#define _POSIX_C_SOURCE 200809L
#include "state.h"
#include <stdlib.h>
#include <string.h>

SpireStateExt ext = {0};
/* `ext` is a file-scope global rather than a member of `GameState` because the
 * Makefile-imposed compilation model compiles each .c independently.  Making it
 * global with `extern` linkage lets commands.c and other modules access the
 * dynamic arrays directly without passing extra pointers through every call. */

/* --- State Initialization & Teardown --- */

void init_game_state(GameState *state) {
  state->gold = 0;
  /* Starting HP is 80/80 per the Slay the Spire Ironclad specification. */
  state->current_hp = 80;
  state->max_hp = 80;
  state->floor = 0;
  /* "NONE" is the sentinel printed by "Where ?" before any room is entered. */
  strcpy(state->current_room, "NONE");

  ext.cards = NULL;
  ext.cards_count = 0;
  ext.cards_capacity = 0;

  ext.relics = NULL;
  ext.relics_count = 0;
  ext.relics_capacity = 0;

  ext.potions = NULL;
  ext.potions_count = 0;
  ext.potions_capacity = 0;
  ext.total_potions = 0;

  ext.enemies = NULL;
  ext.enemies_count = 0;
  ext.enemies_capacity = 0;
}

/**
 * Cleanly releases all dynamic pointer memory instantiated by scaling reallocs
 * tracking exhaustive arrays representing unbounded variable spaces.
 */
void free_game_state(GameState *state) {
  /* (void)state suppresses the unused-parameter warning; all dynamic data lives
   * in the global `ext`, but the function signature keeps the API consistent
   * with init_game_state. */
  (void)state;
  for (int i = 0; i < ext.cards_count; i++)
    free(ext.cards[i].name);
  free(ext.cards);

  for (int i = 0; i < ext.relics_count; i++)
    free(ext.relics[i].name);
  free(ext.relics);

  for (int i = 0; i < ext.potions_count; i++)
    free(ext.potions[i].name);
  free(ext.potions);

  for (int i = 0; i < ext.enemies_count; i++) {
    free(ext.enemies[i].name);
    for (int j = 0; j < ext.enemies[i].eff_cards_count; j++)
      free(ext.enemies[i].eff_cards[j]);
    free(ext.enemies[i].eff_cards);

    for (int j = 0; j < ext.enemies[i].eff_relics_count; j++)
      free(ext.enemies[i].eff_relics[j]);
    free(ext.enemies[i].eff_relics);

    for (int j = 0; j < ext.enemies[i].eff_potions_count; j++)
      free(ext.enemies[i].eff_potions[j]);
    free(ext.enemies[i].eff_potions);
  }
  free(ext.enemies);
}

/* --- Internal State Lookup & Provision Functions --- */

/* Linear search is acceptable here because the card list is typically small
 * (dozens, not thousands).  Matching is case-sensitive and exact. */
int find_card(GameState *state, const char *name) {
  (void)state;
  for (int i = 0; i < ext.cards_count; i++) {
    if (strcmp(ext.cards[i].name, name) == 0)
      return i;
  }
  return -1;
}

Card *get_or_create_card(GameState *state, const char *name) {
  int idx = find_card(state, name);
  if (idx != -1)
    return &ext.cards[idx];

  // Double capacity when unbounded structure thresholds are breached
  if (ext.cards_count == ext.cards_capacity) {
    ext.cards_capacity = ext.cards_capacity == 0 ? 8 : ext.cards_capacity * 2;
    ext.cards = realloc(ext.cards, ext.cards_capacity * sizeof(Card));
  }
  Card *c = &ext.cards[ext.cards_count++];
  c->name = strdup(name);
  c->base_count = 0;
  c->upgraded_count = 0;
  /* is_exhaust defaults to 0; marking as exhaust requires a separate
   * "Ironclad marks card <Name> as exhaust" command.  A card created purely
   * through get_or_create_card (e.g. via "learns ... is effective against")
   * will have 0 copies but can still be tagged as exhaust. */
  c->is_exhaust = 0;
  return c;
}

int find_relic_index(GameState *state, const char *name) {
  (void)state;
  for (int i = 0; i < ext.relics_count; i++) {
    if (strcmp(ext.relics[i].name, name) == 0)
      return i;
  }
  return -1;
}

int find_potion_index(GameState *state, const char *name) {
  (void)state;
  for (int i = 0; i < ext.potions_count; i++) {
    if (strcmp(ext.potions[i].name, name) == 0)
      return i;
  }
  return -1;
}

int find_enemy_index(GameState *state, const char *name) {
  (void)state;
  for (int i = 0; i < ext.enemies_count; i++) {
    if (strcmp(ext.enemies[i].name, name) == 0)
      return i;
  }
  return -1;
}

Enemy *get_or_create_enemy(GameState *state, const char *name) {
  int idx = find_enemy_index(state, name);
  if (idx != -1)
    return &ext.enemies[idx];

  if (ext.enemies_count == ext.enemies_capacity) {
    ext.enemies_capacity =
        ext.enemies_capacity == 0 ? 8 : ext.enemies_capacity * 2;
    ext.enemies = realloc(ext.enemies, ext.enemies_capacity * sizeof(Enemy));
  }
  Enemy *e = &ext.enemies[ext.enemies_count++];
  e->name = strdup(name);
  /* defeated starts at 0; incremented only when combat is won (i.e.
   * at least one effective card/relic/potion is currently held). */
  e->defeated = 0;
  /* Each effectiveness category (cards, relics, potions) gets its own
   * dynamically grown array so that codex queries can iterate per-type. */
  e->eff_cards = NULL;
  e->eff_cards_count = 0;
  e->eff_cards_capacity = 0;
  e->eff_relics = NULL;
  e->eff_relics_count = 0;
  e->eff_relics_capacity = 0;
  e->eff_potions = NULL;
  e->eff_potions_count = 0;
  e->eff_potions_capacity = 0;
  return e;
}
