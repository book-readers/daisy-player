/* daisy2.02.c - functions to insert daisy2.02 info into a struct.
 *
 * Copyright (C)2003-2019 J. Lemmens
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General
 * Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to the Free Software Foundation, Inc.,
 * 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
*/

#include "daisy.h"

static void free_page_refs (misc_t *misc)
{
   int n;

   for (n = 0; n < misc->total_page_refs; n++)
   {
      free (misc->page_refs[n].smil);
      free (misc->page_refs[n].id);
   } // for
   free (misc->page_refs);
   misc->page_refs = NULL;
   misc->total_page_refs = 0;
} // free_page_refs

static void add_page_ref (misc_t *misc, const char *href, int page)
{
// href is "file.smil#id", as found in a page marker of ncc.html
   char *smil, *id;
   page_ref_t *refs;

   if (href == NULL || page <= 0 || ! strchr (href, '#'))
      return;
   smil = strdup (href);
   id = strchr (smil, '#');
   *id++ = 0;
   refs = realloc (misc->page_refs,
                   (misc->total_page_refs + 1) * sizeof (page_ref_t));
   if (refs == NULL)
   {
      free (smil);
      return;
   } // if
   misc->page_refs = refs;
   refs[misc->total_page_refs].id = strdup (id);
// keep only the file name: the smil files are looked up by name anyway
   refs[misc->total_page_refs].smil =
                     strdup (basename (convert_URL_name (misc, smil)));
   refs[misc->total_page_refs].page = page;
   misc->total_page_refs++;
   free (smil);
} // add_page_ref

int get_page_number_2 (misc_t *misc, const char *smil_file, const char *id)
{
// function for daisy 2.02
// The page markers are taken from ncc.html when the book is loaded
// (see fill_daisy_struct_2 ()). They point to an element (<par> or
// <text>) of a smil file. If the element with this id in smil_file is
// one of them, set the current page number.
   char *smil_name, *smil_copy;
   int n, found = 0;

   if (misc->total_page_refs == 0 || id == NULL || *id == 0)
      return 0;
   if (smil_file == NULL || *smil_file == 0)
      return 0;
   smil_copy = strdup (smil_file);
   smil_name = basename (smil_copy);
   for (n = 0; n < misc->total_page_refs; n++)
   {
      if (strcmp (misc->page_refs[n].id, id) == 0 &&
          strcasecmp (misc->page_refs[n].smil, smil_name) == 0)
      {
         misc->current_page_number = misc->page_refs[n].page;
         found = 1;
         break;
      } // if
   } // for
   free (smil_copy);
   return found;
} // get_page_number_2

void parse_smil_2 (misc_t *misc, my_attribute_t *my_attribute, daisy_t *daisy)
{
// function for daisy 2.02
   htmlDocPtr doc;
   xmlTextReaderPtr parse;

   misc->total_time = 0;
   misc->current = 0;
   while (1)
   {
      if (misc->current == misc->total_items)
         break;
      if (! daisy[misc->current].smil_file)
         continue;
      if (*daisy[misc->current].smil_file == 0)
         continue;
      if (! (doc = htmlParseFile (daisy[misc->current].smil_file, "UTF-8")))
         failure (misc, daisy[misc->current].smil_file,
                  file_errno (daisy[misc->current].smil_file));
      if (! (parse = xmlReaderWalker (doc)))
      {
         int e;
         char str[MAX_STR];

         e = file_errno (daisy[misc->current].smil_file);
         snprintf (str, MAX_STR,
                gettext ("Cannot read %s"), daisy[misc->current].smil_file);
         failure (misc, str, e);
      } // if

// parse this smil
      if (*daisy[misc->current].smil_anchor)
      {
         while (1)
         {
            if (! get_tag_or_label (misc, my_attribute, parse))
               break;
            if (strcasecmp (my_attribute->id,
                            daisy[misc->current].smil_anchor) == 0)
            {
               free (daisy[misc->current].xml_anchor);
               daisy[misc->current].xml_anchor = strdup ("");
               if (strchr (my_attribute->src, '#'))
               {
                  free (daisy[misc->current].xml_anchor);
                  daisy[misc->current].xml_anchor = strdup
                         (strchr (my_attribute->src, '#') + 1);
                  *strchr (my_attribute->src, '#') = 0;
               } // if
               set_realpath_name (misc->daisy_mp,
                                  convert_URL_name (misc, my_attribute->src),
                                  &daisy[misc->current].xml_file);
               break;
            } // if                                           
         } // while
      } // if smil_anchor
      daisy[misc->current].duration = 0;
      *daisy[misc->current].first_id =  0;
      while (1)
      {
         if (! get_tag_or_label (misc, my_attribute, parse))
            break;
         if (strcasecmp (misc->tag, "audio") == 0)
         {
            if (! *daisy[misc->current].first_id)
            {
               if (*my_attribute->id)
                  strcpy (daisy[misc->current].first_id, my_attribute->id);
            } // if
            misc->has_audio_tag = 1;
            set_realpath_name (misc->daisy_mp,
                        convert_URL_name (misc, my_attribute->src),
                        &misc->current_audio_file);
            get_clips (misc, my_attribute);
            daisy[misc->current].begin = misc->clip_begin;
            daisy[misc->current].duration +=
                     misc->clip_end - misc->clip_begin;
            while (1)
            {
               if (*my_attribute->id)
                  strcpy (daisy[misc->current].last_id, my_attribute->id);
               if (! get_tag_or_label (misc, my_attribute, parse))
                  break;
               if (misc->current + 1 < misc->total_items &&
                   daisy[misc->current + 1].smil_anchor != NULL)
               {
                  if (strcasecmp (my_attribute->id,
                                  daisy[misc->current + 1].smil_anchor) == 0)
                  {
                     break;
                  } // if
               } // if
               if (strcasecmp (misc->tag, "audio") == 0)
               {
                  get_clips (misc, my_attribute);
                  daisy[misc->current].duration +=
                                  misc->clip_end - misc->clip_begin;
               } // if (strcasecmp (misc->tag, "audio") == 0)
            } // while
            if (misc->current + 1 < misc->total_items)
               if (*daisy[misc->current + 1].smil_anchor)
                  if (strcasecmp (my_attribute->id,
                            daisy[misc->current + 1].smil_anchor) == 0)
                     break;
         } // if (strcasecmp (misc->tag, "audio") == 0)
      } // while
      xmlTextReaderClose (parse);
      xmlFreeDoc (doc);
      misc->total_time += daisy[misc->current].duration;
      misc->current++;
      if (misc->current >= misc->total_items)
         return;
   } // while
} // parse_smil_2

void get_label_2 (misc_t *misc, daisy_t *daisy, int indent, int i)
{
   strncpy (daisy[i].label, misc->label, 80);
   daisy[i].label[80] = 0;
   if (misc->verbose)
      printf ("\r\n%d %s", i + 1, daisy[i].label);
   if (misc->displaying == misc->max_y)
      misc->displaying = 1;
   if (*daisy[i].class)
   {
      if (strcasecmp (daisy[i].class, "pagenum") == 0)
         daisy[i].x = 0;
      else
         if (daisy[i].x == 0)
            daisy[i].x = indent + 3;
   } // if
} // get_label_2

void fill_daisy_struct_2 (misc_t *misc, my_attribute_t *my_attribute,
                 daisy_t *daisy)
{
   int indent, i;
   xmlTextReaderPtr ncc;
   htmlDocPtr doc;
   char *heading_href = NULL;

   if (! (doc = htmlParseFile (misc->ncc_html, "UTF-8")))
      failure (misc, misc->ncc_html, file_errno (misc->ncc_html));
   if (! (ncc = xmlReaderWalker (doc)))
   {
      int e;

      e = file_errno (misc->ncc_html);
      snprintf (misc->str, MAX_STR, gettext ("Cannot read %s"), misc->ncc_html);      failure (misc, misc->str, e);
   } // if

   free_page_refs (misc);
   i = misc->displaying = misc->depth = 0;
   indent = 0;
   if (misc->verbose)
      printf ("\n");
   while (1)
   {
      if (! get_tag_or_label (misc, my_attribute, ncc))
         break;
      if (strcasecmp (my_attribute->class, "page-normal") == 0)
      {
         char *href = NULL;

         do
         {
            if (! get_tag_or_label (misc, my_attribute, ncc))
               break;
            if (strcasecmp (misc->tag, "a") == 0 && *my_attribute->href)
            {
               free (href);
               href = strdup (my_attribute->href);
            } // if
         } while (*misc->label == 0);
         daisy[i].page_number = atoi (misc->label);
// a page marker pointing to the same place as the last heading starts
// with that item, not with the next one
         if (i > 0 && href && heading_href &&
             strcasecmp (href, heading_href) == 0)
            daisy[i - 1].page_number = daisy[i].page_number;
         add_page_ref (misc, href, daisy[i].page_number);
         free (href);
      } // if (strcasecmp (my_attribute->class, "page-normal")

      if (strcasecmp (misc->tag, "h1") == 0 ||
          strcasecmp (misc->tag, "h2") == 0 ||
          strcasecmp (misc->tag, "h3") == 0 ||
          strcasecmp (misc->tag, "h4") == 0 ||
          strcasecmp (misc->tag, "h5") == 0 ||
          strcasecmp (misc->tag, "h6") == 0)
      {
         daisy[i].level = misc->tag[1] - '0';
         if (daisy[i].level < 1)
            daisy[i].level = 1;
         if (daisy[i].level > misc->depth)
            misc->depth = daisy[i].level;
         daisy[i].x = daisy[i].level + 3 - 1;
         indent = daisy[i].x =
                     (daisy[i].level - 1) * 3 + 1;
         do
         {
            if (! get_tag_or_label (misc, my_attribute, ncc))
               break;
         } while (strcasecmp (misc->tag, "a") != 0);
         free (heading_href);
         heading_href = strdup (my_attribute->href);
         free (daisy[i].smil_anchor);
         daisy[i].smil_anchor = strdup ("");
         if (strchr (my_attribute->href, '#'))
         {
            free (daisy[i].smil_anchor);
            daisy[i].smil_anchor = strdup
                   (strchr (my_attribute->href, '#') + 1);
            *strchr (my_attribute->href, '#') = 0;
         } // if
         if (! set_realpath_name (misc->daisy_mp, convert_URL_name (misc,
                        my_attribute->href), &daisy[i].smil_file))
         {
            snprintf (misc->str, MAX_STR,
                      gettext ("Cannot read %s"), my_attribute->href);
            failure (misc, misc->str, ENOENT);
         } // if
         do
         {
            if (! get_tag_or_label (misc, my_attribute, ncc))
               break;
         } while (*misc->label == 0);
         get_label_2 (misc, daisy, indent, i);
         if (misc->verbose)
         {
            if (daisy[i].page_number != 0)
               printf (" (%d) ", daisy[i].page_number);
         } // if
         i++;
         daisy[i].page_number =
                    daisy[i - 1].page_number;
      } // if (strcasecmp (misc->tag, "h1") == 0 || ...
   } // while
   free (heading_href);
   misc->displaying = i;
   parse_smil_2 (misc, my_attribute, daisy);
   xmlTextReaderClose (ncc);
   xmlFreeDoc (doc);
} // fill_daisy_struct_2
