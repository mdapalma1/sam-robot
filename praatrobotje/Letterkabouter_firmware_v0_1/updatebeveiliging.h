// Draadloos updaten (/update) alleen met een wachtwoord dat de eigenaar zelf kiest (17-12-2026).
// Zonder gekozen wachtwoord staat /update DICHT; via USB updaten kan altijd.
// Let op: het wachtwoord gaat zonder versleuteling over het thuisnetwerk (gewone http, zoals de rest van de pagina's).
#pragma once
#include <WebServer.h>
#include <HTTPUpdateServer.h>
#include <Preferences.h>

const char UPDATE_WACHTWOORD_HTML[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="nl"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Beveiliging</title>
<style>body{font:17px system-ui;padding:18px;max-width:440px;margin:auto}input,button{font:inherit;width:100%;padding:10px;margin:6px 0;box-sizing:border-box}</style>
<h1>Wachtwoord voor nieuwe firmware</h1>
<p>Nieuwe firmware laden via <b>/update</b> kan pas als je hier zelf een wachtwoord kiest (minstens 8 tekens).
Bij het laden vraagt de browser dan om gebruiker <b>beheer</b> en dit wachtwoord.</p>
<form method="POST" action="/api/update-wachtwoord">
<input name="oud" type="password" placeholder="huidig wachtwoord (leeg als er nog geen is)">
<input name="nieuw" type="password" placeholder="nieuw wachtwoord" minlength="8" required>
<input name="nieuw2" type="password" placeholder="nieuw wachtwoord nog een keer" minlength="8" required>
<button>Opslaan (het apparaat start daarna opnieuw)</button></form>
<p><a href="/">terug</a></p></html>)HTML";

inline void beveiligUpdate(WebServer &server, HTTPUpdateServer &upd, Preferences &prefs) {
  String pw = prefs.getString("updpw", "");
  if (pw.length()) upd.setup(&server, "/update", "beheer", pw.c_str());
  else server.on("/update", HTTP_ANY, [&server]() {
    server.sendHeader("Location", "/beveiliging"); server.send(302, "text/plain", "kies eerst een wachtwoord");
  });
  server.on("/beveiliging", HTTP_GET, [&server]() { server.send_P(200, "text/html", UPDATE_WACHTWOORD_HTML); });
  server.on("/api/update-wachtwoord", HTTP_POST, [&server, &prefs]() {
    String huidig = prefs.getString("updpw", ""), oud = server.arg("oud"), nieuw = server.arg("nieuw");
    auto antwoord = [&server](int code, const char *t) {
      server.send(code, "text/html; charset=utf-8",
                  String("<meta name=viewport content='width=device-width'><body style='font-family:sans-serif;padding:20px'><p>") + t +
                  "</p><p><a href='/beveiliging'>terug</a></p></body>");
    };
    if (huidig.length() && oud != huidig) { antwoord(403, "Het huidige wachtwoord klopt niet."); return; }
    if (nieuw.length() < 8) { antwoord(400, "Kies een wachtwoord van minstens 8 tekens."); return; }
    if (nieuw != server.arg("nieuw2")) { antwoord(400, "De twee nieuwe wachtwoorden zijn niet hetzelfde."); return; }
    prefs.putString("updpw", nieuw);
    antwoord(200, "Opgeslagen. Het apparaat start opnieuw; daarna werkt /update met gebruiker 'beheer' en dit wachtwoord.");
    delay(1500); ESP.restart();
  });
}
