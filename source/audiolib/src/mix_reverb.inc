/*
 Copyright (C) 2009 Jonathon Fowler <jf@jonof.id.au>

 This program is free software; you can redistribute it and/or
 modify it under the terms of the GNU General Public License
 as published by the Free Software Foundation; either version 2
 of the License, or (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

 See the GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program; if not, write to the Free Software
 Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

 */

template <typename T>
void MV_Reverb(char const *src, char * const dest, const fix16_t volume, int count)
{
    auto input  = (T const *)src;
    auto output = (T *)dest;

    do
    {
        auto const isample0 = CONVERT_SAMPLE_TO_SIGNED<T>(*input++);
        *output++ = CONVERT_SAMPLE_FROM_SIGNED<T>(SCALE_SAMPLE(isample0, volume));
    }
    while (--count > 0);
}

template void MV_Reverb<int16_t>(char const *src, char * const dest, const fix16_t volume, int count);
