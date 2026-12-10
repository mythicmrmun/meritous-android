//
//   i18n.h
//
//   This file is part of Meritous.
//
//   Meritous is free software: you can redistribute it and/or modify
//   it under the terms of the GNU General Public License as published by
//   the Free Software Foundation, either version 3 of the License, or
//   (at your option) any later version.
//
//   Meritous is distributed in the hope that it will be useful,
//   but WITHOUT ANY WARRANTY; without even the implied warranty of
//   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//   GNU General Public License for more details.
//
//   You should have received a copy of the GNU General Public License
//   along with Meritous.  If not, see <http://www.gnu.org/licenses/>.
//

// Exposes internationalization functionalities

#ifndef I18N_H
#define I18N_H

// Android port: gettext is only used when ENABLE_NLS is defined (as on
// Linux distributions). Windows and Android builds are English-only.
#ifdef ENABLE_NLS
#include <libintl.h>
#define _(String)  gettext(String)
#else
#define _(String)  (String)
#endif
#define N_(String) String
extern char* i18n_nonempty(const char *__msgid);
extern void i18n_init(void);

#endif
