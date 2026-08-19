/**
    oui_database.h : IEEE OUI lookup interface
    Description: Resolves globally administered MAC prefixes to vendor names.
    Copyright 2026 Daniel Wilson
    SPDX-License-Identifier: MIT
*/

#pragma once

#ifndef _OUI_DATABASE_H_
#define _OUI_DATABASE_H_

#include <stdint.h>

/**
 * @brief Resolve a MAC address against the generated IEEE OUI table.
 * @param a_mac Six-byte MAC address.
 * @return Stable vendor string when found; NULL for unknown, multicast, locally
 *         administered, or invalid addresses.
 */
const char *oui_database_lookup( const uint8_t *a_mac );

#endif // _OUI_DATABASE_H_
