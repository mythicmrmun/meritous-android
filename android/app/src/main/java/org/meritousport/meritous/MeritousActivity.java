/*
 * MeritousActivity.java
 *
 * This file is part of Meritous.
 *
 * Meritous is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Meritous is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Meritous.  If not, see <http://www.gnu.org/licenses/>.
 */
package org.meritousport.meritous;

import org.libsdl.app.SDLActivity;

public class MeritousActivity extends SDLActivity {
    // SDL2, SDL2_image and SDL2_mixer are linked statically into libmain.so.
    @Override
    protected String[] getLibraries() {
        return new String[] { "main" };
    }
}
