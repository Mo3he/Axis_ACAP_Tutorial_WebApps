# Exercise: 01-fastcgi

This is the lesson's app with 5 pieces taken out. Fill in each TODO, then build and install it as in the lesson. The [lesson](../README.md#build-it-yourself) explains each step; the finished code is in [../app](../app).

1. `app/manifest.json`: Add the address label.cgi to httpConfig, for administrators only.

   <details><summary>Hint</summary>

   It looks like the entry for status.cgi, with another name and access. A comma goes between the two.

   </details>

2. `app/main.c`: Return NULL when the body is longer than MAX_BODY bytes.

   <details><summary>Hint</summary>

   FCGX_GetStr() has read at most MAX_BODY + 1 bytes, and length says how many.

   </details>

3. `app/main.c`: Return FALSE when the label has less than 1 or more than MAX_LABEL characters.

   <details><summary>Hint</summary>

   length counts characters, not bytes: an å is one character, but two bytes.

   </details>

4. `app/main.c`: Refuse a request that isn't application/json: answer with the status 415 Unsupported Media Type and the text Send application/json, and return.

   <details><summary>Hint</summary>

   variable(request, "CONTENT_TYPE") gives the type, which can have more behind it, such as a character set. So compare only the start, with g_str_has_prefix().

   </details>

5. `app/main.c`: Answer the request with answer(), and then send the answer with FCGX_Finish_r().

   <details><summary>Hint</summary>

   Both take &request, and answer() also needs &app.

   </details>

To compare your files with the lesson's, run `./check.sh` in this folder. It shows only the lines that differ.

This folder is generated from the lesson by `tools/exercises.mjs`; change the lesson and `exercise.json`, not these files.
