/*
 * JMLib - Portable JuggleMaster Library
 * Version 2.1
 * (C) Per Johan Groland 2000-2008, Gary Briggs 2003
 *
 * Based on JuggleMaster Version 1.60
 * Copyright (c) 1995-1996 Ken Matsuoka
 *
 * JuggleSaver support based on Juggler3D
 * Copyright (c) 2005-2008 Brian Apps <brian@jugglesaver.co.uk>
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT  ANY  WARRANTY;  without   even  the  implied  warranty  of
 * MERCHANTABILITY or  FITNESS FOR A PARTICULAR PURPOSE.   See the
 * Modified BSD License for more details.
 */ 

#include "validator.h"

/*
 * Some notes on the implementation:
 *
 * - The site validator is entirely independent from the rest of jmlib.
 * - Notation:
 *   VSS  = Vanilla Siteswap (e.g. 534)
 *   MSS  = Multiplexed Siteswap (e.g. 25[75]51)
 *   SSS  = Sync Siteswap (e.g. (4,2x)(2x,4) and ([6x6],2)(2,[6x6]) )
 *          (The last example is a sync multiplexed site.)
 *
 * - The implementation is done in two parts:
 *   * Validate syntax
 *   * Validate site
 *   This is not the most effective methods (that would be to validate syntax
 *   on the fly when validating the site). This method is however more flexible
 *   in that it allows the syntax to be validated separately.
 *
 */

JML_INT32 JMSiteValidator::siteDigit(JML_INT8 s) {
  if (s >= '0' && s <= '9')
    return (JML_INT32)(s - '0');
  else if (s >= 'a' && s <= 'z')
    return (JML_INT32)(s - 'a' + 10);
  else if (s >= 'A' && s <= 'Z')
    return (JML_INT32)(s - 'A' + 10);
  else
    return -1;
}

JML_INT8 JMSiteValidator::siteChar(JML_INT32 c) {
  if (c >= 0 && c <= 9)
    return (JML_CHAR)(c + '0');
  else if (c >= 10 && c <= 35)
    return (JML_CHAR)(c - 10 + 'a');
  else
    return -1;
}

JML_INT32 JMSiteValidator::ballCount = -1;

// Returns the ball count of the last verified pattern, or -1 if the
// pattern was invalid or no pattern has been validated yet
JML_INT32 JMSiteValidator::getBallCount() {
  return ballCount;
}

// Scans a MSS for valid syntax
bool JMSiteValidator::scanMSS(JML_CHAR*& site) {
  //printf("scanMSS('%s')\n", site);

  site++;

  if (*site == ']') // empty multiplex throw
    return false;

  while (*site != ']') {
    //printf("scanning: %c\n", *site);
    
    if (*site == '\0') return false; // premature end of site

    if (siteDigit(*site) == -1) // only single site throws may appear
      return false;

    site++;
  }

  return true;
}

// Scans a SSS for valid syntax
bool JMSiteValidator::scanSSS(JML_CHAR*& site) {
  //printf("scanSSS('%s')\n", site);

  //printf("scanning: %c\n", *site);
  site++; // skip '('
 
  if (*site == '\0') return false; // premature end of site

  if (*site == '[') { // multiplex throw
    if (!scanMSS(site)) return false;
    //printf("multiplex ok -> now at %c\n", *site);
  }
  else if (siteDigit(*site) == -1) // single throw
    return false;
  
  //printf("scanning: %c\n", *site);
  site++; // skip to ', or 'x'
  //printf("now at %c\n", *site);


  // skip x if present
  if (*site == 'x') {
    //printf("scanning: %c\n", *site);
    site++;
  }

  if (*site != ',') // ',' expected
    return false;

  //printf("scanning: %c\n", *site);
  site++;
  if (*site == '\0') return false; // premature end of site

  if (*site == '[') { // multiplex throw
    if (!scanMSS(site)) return false;
  }
  else if (siteDigit(*site) == -1) // single throw
    return false;

  //printf("scanning: %c\n", *site);
  site++; // skip to ')' or x

  // skip x if present
  if (*site == 'x') {
    //printf("scanning: %c\n", *site);
    site++;
  }

  if (*site != ')') // ')' expected
    return false;

  //printf("scanning: %c\n", *site);
  site++;

  return true;
}

// Scans a site for valid syntax
bool JMSiteValidator::scanSite(JML_CHAR* site) {
  if (*site == '(') { // sync site
    while (*site == '(') {
      if (!scanSSS(site)) return false;
    }
    if (*site != '\0') // rubbish after site end
      return false;
  }
  else {
    while (*site != '\0') {
      //printf("scanning: %c\n", *site);
      if (*site == '[') {
	if (!scanMSS(site)) return false;
	site++;
	//printf("read: %c\n", *site);
      }
      else if (siteDigit(*site) == -1) // only single site throws may appear
	return false;
      else
	site++;
    }
  }
  return true;
}

bool JMSiteValidator::validateSiteSyntax(JML_CHAR* site) {
  // Check for valid characters
  for (JML_INT32 i = 0; i < (JML_INT32)strlen(site); i++) {
    if (site[i] != '[' && site[i] != ']' && site[i] != '(' &&
	site[i] != ')' && site[i] != ',') {
      if (siteDigit(site[i]) == -1)
	return false;
    }
  }

  return scanSite(site);
}

// Bounds validateSSS's 1024-byte expansion buffer; the engine only juggles JML_MAX_SITELEN (56) anyway
static const size_t MAX_VALIDATED_SITE_LENGTH = 256;

bool JMSiteValidator::validateSite(JML_CHAR* site) {
  if (site == 0 || *site == 0 || strlen(site) > MAX_VALIDATED_SITE_LENGTH)
    return false;

  if (validateSiteSyntax(site)) {
    if (site[0] == '(') // SSS
      return validateSSS(site);
    else // VSS or MSS
      return validateMSS(site);
  }
  return false;
}

/*
 * Let VSS be the siteswap to validate.
 * Let LS be a sequence of 1's the length of VSS
 *
 * Algorithm:
 *
 * for (i = 0; i <= len(VSS)-1; i++)
 *   x = VSS(i);
 *   LS((i+x) mod len(VSS))--;
 *
 * VSS is valid iff LS is a sequence of zeros
 *
 * Note: The method validateMSS validates VSSs as well.
 */
bool JMSiteValidator::validateVSS(JML_CHAR* site) {
  JML_INT32 i, x;
  JML_INT32 len = (JML_INT32)strlen(site);
  JML_CHAR* ls;
  bool ret = true;

  if(1 == len && -1 != siteDigit(site[0])) return true;

  ls = new JML_CHAR[len+1];
  memset(ls, 1, len);

  for (i = 0; i < len; i++) {
    x = siteDigit(site[i]);

		if (x == -1) {
			delete ls;	
			return false;
		}

    ls[(i+x)%len]--;
  }
  
  for (i = 0; i < len; i++) {
    if (ls[i] != 0) {
      ret = false;
    }
  }

  delete ls;
  return ret;
}

bool JMSiteValidator::validateSSS(JML_CHAR* site) {
  //char* MSS = new char(len+1); will crash! why?
  JML_CHAR MSS[1024];

  if (strlen(site) > MAX_VALIDATED_SITE_LENGTH)
    return false;

  if (transSyncMSS(MSS, site)) {
    bool ret = validateMSS(MSS);
    //delete MSS;
    return ret;
  }
  else
    return false;
}

/*
 * The throw capacity LS of a MSS is the amount of balls multiplexed for each throw.
 * e.g. for [54]24 the throw capacity is 211.
 *
 * A MSS can be validated by calculating the throw capacity and then verifying it using
 * the same algorithm as used for a VSS with the exception that the modulo must be calculated
 * from the throw count of the pattern (since this will be different from the length).
 *
 * This implementation can also be used to validate a VSS.
 *
 */
bool JMSiteValidator::validateMSS(JML_CHAR* site) {
  //MSS* mss = new MSS(site);
  JML_INT32 i, x;
  JML_INT32 len = (JML_INT32)strlen(site);
  JML_CHAR* ls;
  JML_INT32 lsLen = 0;
  JML_INT32 throwCount = 0;

  ballCount = 0;

  if(1 == len && -1 != siteDigit(site[0])) return true;

  ls = new JML_CHAR[len]; // Guaranteed to be long enough
  memset(ls, 0, len);
  
  for (i = 0; i < len; i++) {
    if (site[i] == '[') {
      while (site[++i] != ']') {
        ls[lsLen]++;
      }
      lsLen++;
      continue;
    }
    else {
      ls[lsLen++]++;
    }
  }

  /*
  for (i = 0; i < lsLen; i++) {
    printf("ls[%d] = %d\n", i, ls[i]);
  }
  */

  for (i = 0; i < len; i++) {
    if (site[i] == '[') {
      while (site[++i] != ']') {
        x = siteDigit(site[i]);
        ls[(throwCount+x)%lsLen]--;

        ballCount += x;

        /*
        printf("throw %d lands at position %d (%d+%d mod %d)\n", x, (throwCount+x)%lsLen,
               throwCount, x, lsLen);
        for (int j = 0; j < lsLen; j++)
          printf("ls[%d] = %d\n", j, ls[j]);
        */
      }
      throwCount++;
      continue;
    }
    else {
      x = siteDigit(site[i]);
      ls[(throwCount+x)%lsLen]--;
      ballCount += x;
      
      /*
      printf("throw %d lands at position %d (%d+%d mod %d)\n", x, (throwCount+x)%lsLen,
	     throwCount, x, lsLen);
      for (int j = 0; j < lsLen; j++)
	printf("ls[%d] = %d\n", j, ls[j]);
      */

      throwCount++;
    }
  }

  if (throwCount != 0)
    ballCount = ballCount / throwCount;

  for (i = 0; i < lsLen; i++) {
    if (ls[i] != 0) {
      delete ls;
      return false;
    }
  }

  delete ls;
  return true;
}

bool JMSiteValidator::isMSS(JML_CHAR* site) {
  JML_INT32 len = (JML_INT32)strlen(site);
  
  if (!validateSiteSyntax(site)) return false;
  if (site[0] == '(') return false;

  // reject invalid site (neither vss or mss)
  if (!validateMSS(site)) return false;
  
  for (int i = 0; i < len; i++) {
    if (site[i] == '[')
      return true; // a valid site with a bracket is a mss
  }
  
  return false; // this means we have a vss
}

bool JMSiteValidator::isSSS(JML_CHAR* site) {
  JML_INT32 len = (JML_INT32)strlen(site);
  
  // reject invalid site (neither vss or mss or sss)
  if (!validateSSS(site)) return false;
  
  for (int i = 0; i < len; i++) {
    if (site[i] == '(')
      return true; // a valid site with a parenthesis is a sss
  }
  
  return false; // this means we have a vss
}


bool JMSiteValidator::transSyncMSS(JML_CHAR* MSS, JML_CHAR* SSS) {
  JML_INT32 i, x;
  JML_INT32 len = (JML_INT32)strlen(SSS);
  JML_INT32 add = 1;
  JML_INT32 mssPos = 0;

  memset(MSS, 0, len+1);

  for (i = 0; i < len; i++) {
    //printf("SSS[%d] = %c\n", i, SSS[i]);

    if (SSS[i] == '(' || SSS[i] == ',') { // start of sync throw or second in pair
      if (SSS[i] == '(') add = 1;
      else if (SSS[i] == ',') add = -1;

      i++; // skip '('
      
      if (SSS[i] == '[') { // multiplex in sync throw
	MSS[mssPos++] = '[';
	i++; // skip '['

	while (SSS[i] != ']') {
	  x = siteDigit(SSS[i]);
	  if (x % 2 != 0) return false;

	  if (SSS[i+1] == 'x') {
	    MSS[mssPos++] = siteChar(x+add);
	    i++; // skip 'x'
	  }
	  else
	    MSS[mssPos++] = siteChar(x);
	  
	  i++; // skip to next
	}

	MSS[mssPos++] = ']';
      }
      else { // single sync throw
	x = siteDigit(SSS[i]);
	if (x % 2 != 0) return false;

	if (SSS[i+1] == 'x') {
	  MSS[mssPos++] = siteChar(x+add);
	  i++; // skip 'x'
	}
	else
	  MSS[mssPos++] = siteChar(x);
      }
    }
  }

  return true;
}

static JML_CHAR* copyOut(const std::string& s) {
  JML_CHAR* out = new JML_CHAR[s.size() + 1];
  memcpy(out, s.c_str(), s.size() + 1);
  return out;
}

static std::string trimmed(const std::string& s) {
  size_t b = s.find_first_not_of(" \t\r\n");
  if (b == std::string::npos) return "";
  return s.substr(b, s.find_last_not_of(" \t\r\n") - b + 1);
}

// "(a,b)(c,d)*": the pairs, then each pair again with its throws swapped. Commas and
// parentheses inside a throw (JuggleSaver positions) are skipped by counting depth.
static bool expandSyncRepeat(const std::string& site, std::string& out) {
  if (site.size() < 3 || site[0] != '(' || site.compare(site.size() - 2, 2, ")*") != 0) return false;
  std::string body = site.substr(0, site.size() - 1), swapped;
  size_t i = 0;
  while (i < body.size()) {
    if (body[i] == ' ' || body[i] == '\t' || body[i] == '\r' || body[i] == '\n') { i++; continue; }
    if (body[i] != '(') return false;
    std::string hand[2];
    int h = 0, depth = 1;
    for (i++; i < body.size() && depth > 0; i++) {
      char c = body[i];
      if (c == '(') depth++;
      else if (c == ')') depth--;
      if (depth == 1 && c == ',') {
        if (++h > 1) return false;
      }
      else if (depth > 0) hand[h] += c;
    }
    if (depth != 0 || h != 1) return false;
    swapped += "(" + hand[1] + "," + hand[0] + ")";
  }
  out = body + swapped;
  return true;
}

// The beats of a bar of a beat group: a hand marker ("R", "L") takes none, a throw or a multiplex one, a
// sync pair two; -1 for a pair or multiplex not closed in the bar
static int barBeats(const std::string& bar) {
  int beats = 0;
  size_t i = 0, n = bar.size();
  while (i < n) {
    char c = bar[i];
    char next = i + 1 < n ? bar[i + 1] : ' ';
    bool marker = (c == 'R' || c == 'L') &&
                  (next == ' ' || next == '\t' || next == '[' || (next >= '0' && next <= '9') || (next >= 'A' && next <= 'Z'));
    if (c == ' ' || c == '\t' || marker) {
      i++;
      continue;
    }
    if (c == '(') {
      int depth = 0;
      for (; i < n; i++) {
        depth += bar[i] == '(' ? 1 : bar[i] == ')' ? -1 : 0;
        if (depth == 0) break;
      }
      if (i == n) return -1;
      i++;
      beats += 2;
      continue;
    }
    beats++;
    if (c == '[') {
      while (i < n && bar[i] != ']') i++;
      if (i == n) return -1;
      i++;
      continue;
    }
    // the throw, then its modifiers up to the next space, multiplex or hand marker
    for (i++; i < n && bar[i] != ' ' && bar[i] != '\t' && bar[i] != '['; i++) {
      if (bar[i] == '(') {
        while (i < n && bar[i] != ')') i++;
        continue;
      }
      char after = i + 1 < n ? bar[i + 1] : ' ';
      if ((bar[i] == 'R' || bar[i] == 'L') &&
          (after == ' ' || after == '\t' || after == '[' || (after >= '0' && after <= '9') || (after >= 'A' && after <= 'Z')))
        break;
    }
  }
  return beats;
}

// "<a|b><c|d>": beat groups joined bar by bar into "<a c|b d>". A group ends at a '>'
// followed by another group or the end; "@(..)>(..)" is a catch position.
static bool joinBeatGroups(const std::string& site, std::string& out) {
  std::vector<std::vector<std::string> > groups;
  size_t i = 0;
  while (i < site.size()) {
    if (site[i] == ' ' || site[i] == '\t' || site[i] == '\r' || site[i] == '\n') { i++; continue; }
    if (site[i] != '<') return false;
    size_t start = ++i, end = std::string::npos;
    for (; i < site.size(); i++) {
      if (site[i] != '>') continue;
      size_t next = site.find_first_not_of(" \t\r\n", i + 1);
      if (next == std::string::npos || site[next] == '<') {
        end = i;
        break;
      }
    }
    if (end == std::string::npos) return false;
    std::vector<std::string> bars;
    std::string text = site.substr(start, end - start);
    for (size_t c = 0; c < text.size(); c++) {
      if (text[c] == '\r' || text[c] == '\n') text[c] = ' ';
    }
    size_t from = 0, bar;
    while ((bar = text.find('|', from)) != std::string::npos) {
      bars.push_back(trimmed(text.substr(from, bar - from)));
      from = bar + 1;
    }
    bars.push_back(trimmed(text.substr(from)));
    for (size_t b = 0; b < bars.size(); b++) {
      // every juggler takes as many beats in a group
      if (bars[b].empty() || barBeats(bars[b]) < 0 || barBeats(bars[b]) != barBeats(bars[0])) return false;
    }
    if (!groups.empty() && bars.size() != groups[0].size()) return false;
    groups.push_back(bars);
    i = end + 1;
  }
  if (groups.size() < 2) return false;
  out = "<";
  for (size_t b = 0; b < groups[0].size(); b++) {
    if (b > 0) out += "|";
    for (size_t g = 0; g < groups.size(); g++) out += (g > 0 ? " " : "") + groups[g][b];
  }
  out += ">";
  return true;
}

// "<(a,b)|(c,d)>*": each bar's sync pairs, then the same pairs with their throws swapped (Juggling Lab's
// hands-exchanged repeat), after joining any beat groups; every bar must be sync pairs.
static bool expandPassingRepeat(const std::string& site, std::string& out) {
  if (site.size() < 4 || site[0] != '<' || site.compare(site.size() - 2, 2, ">*") != 0) return false;
  std::string body = trimmed(site.substr(0, site.size() - 1)), joined;
  if (joinBeatGroups(body, joined)) body = joined;
  std::string inner = body.substr(1, body.size() - 2);
  out = "<";
  for (size_t from = 0;;) {
    size_t bar = inner.find('|', from);
    std::string text = trimmed(inner.substr(from, bar == std::string::npos ? std::string::npos : bar - from));
    std::string doubled;
    if (text.empty() || !expandSyncRepeat(text + "*", doubled)) return false;
    out += doubled;
    if (bar == std::string::npos) break;
    out += "|";
    from = bar + 1;
  }
  out += ">";
  return true;
}

JML_CHAR* JMSiteValidator::expandShorthand(const JML_CHAR* site) {
  if (site == NULL) return NULL;
  std::string text = trimmed(site), out;
  if (expandPassingRepeat(text, out) || expandSyncRepeat(text, out) || joinBeatGroups(text, out))
    return copyOut(out);
  return NULL;
}

#ifdef VALIDATOR_STANDALONE
void foo(char* site) {
  printf("Site '%s' is ", site);

  //if (v->validateSite(site))
  if (JMSiteValidator::validateSite(site))
    printf("valid\n");
  else
    printf("invalid\n");
}

int main(void) {
  foo("633");
  foo("4[45]3");
  foo("2[]3");
  foo("2[4]3");
  foo("2[345");
  foo("2]345");
  foo("(2x,4)(4x,2)");
  foo("(2x,4)(4x,2)7");
  foo("8(2x,4)(4x,2)");
  foo("(2x,4)6(4x,2)");
  foo("(2x(4),(4x,2)");
  foo("([2x4],4)([24x],2)");
  foo("([2x4]4,4)([24x],2)");
  foo("([2x4,4)([24x],2)");
  foo("44453");
  foo("6337");
  foo("b");
  foo("b1");
  foo("c1");
  foo("[54]24");
  foo("(6x,4)(4,6x)");
  foo("(7,4)(4,5)");
  foo("(4,2x)(2x,4)");
  foo("(7x,2)(2,5x)");
  foo("spam spam spam!\"#!#§#\"#§%");
  foo("");
  foo(NULL);
  foo("[543]3[45][27]2");
  foo("(4,4)(0,4x)(4,4)(4x,0)");
  foo("([yxy],2)(2,[22])(2,[yxy])([22],2)");
}
#endif
