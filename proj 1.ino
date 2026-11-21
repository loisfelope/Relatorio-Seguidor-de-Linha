#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <RTClib.h>
#include <LiquidCrystal.h>
#include <Preferences.h>

#define RELE_PIN 12
#define BOTAO_PIN 4
#define BOTAO_BOOT 0

LiquidCrystal lcd(13, 14, 27, 26, 25, 33);
RTC_DS3231 rtc;
WebServer server(80);
Preferences preferences;

bool estadoRele = false;
bool estadoBotaoAnterior = HIGH;
int ultimoMinutoVerificado = -1;

const char* ssid = "ESP32_SmartTimer";
const char* password = "admin";

typedef struct __attribute__((packed)) {
  bool ativo;
  uint8_t onH, onM, offH, offM;
  bool dias[7];
} Agenda;

Agenda agendas[10];

const char* paginaHTML = R"rawliteral(
<!DOCTYPE html><html>
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Painel de Controle Avançado</title>
  <style>
    :root{--bg-principal:#121212;--bg-card:#1e1e1e;--bg-input:#2a2a2a;--borda:#333;--texto-claro:#e0e0e0;--texto-secundario:#888;--destaque:#00d2ff;--sucesso:#00e676;--erro:#ff1744;}
    body{font-family:'Segoe UI',Tahoma,Geneva,Verdana,sans-serif;background:var(--bg-principal);color:var(--texto-claro);margin:0;padding:0;}
    .header{background:linear-gradient(135deg,#101010,#1a1a1a);padding:25px 15px;text-align:center;font-size:24px;font-weight:bold;border-bottom:1px solid var(--borda);box-shadow:0 4px 15px rgba(0,0,0,0.5);letter-spacing:1px;color:#fff;}
    .header span{color:var(--destaque);}
    .tabs{display:flex;background:var(--bg-card);border-bottom:2px solid var(--borda);}
    .tab{flex:1;padding:18px;text-align:center;cursor:pointer;color:var(--texto-secundario);font-weight:bold;transition:all 0.3s ease;text-transform:uppercase;font-size:14px;letter-spacing:1px;}
    .tab.active{color:var(--destaque);border-bottom:3px solid var(--destaque);background:rgba(0,210,255,0.05);}
    .content{padding:20px 15px;display:none;animation:fadeIn 0.4s ease;}
    .content.active{display:block;}
    @keyframes fadeIn{from{opacity:0;transform:translateY(10px);}to{opacity:1;transform:translateY(0);}}
    .card{background:var(--bg-card);border-radius:16px;padding:25px;margin-bottom:20px;box-shadow:0 8px 25px rgba(0,0,0,0.6);border:1px solid #2a2a2a;max-width:450px;margin:0 auto 20px;}
    .clock{font-size:55px;text-align:center;color:var(--destaque);margin:20px 0 30px;font-weight:300;text-shadow:0 0 20px rgba(0,210,255,0.3);font-variant-numeric:tabular-nums;}
    .btn{width:100%;padding:16px;border:none;border-radius:12px;font-size:16px;font-weight:bold;color:white;margin-bottom:15px;cursor:pointer;transition:all 0.3s;text-transform:uppercase;letter-spacing:1.5px;box-shadow:0 4px 15px rgba(0,0,0,0.3);}
    .btn:active{transform:scale(0.98);}
    .btn-on{background:linear-gradient(135deg,#00b09b,#96c93d);}
    .btn-off{background:linear-gradient(135deg,#cb2d3e,#ef473a);}
    .btn-sync{background:linear-gradient(135deg,#1e3c72,#2a5298);border:1px solid #3a62a8;}
    .status-row{display:flex;justify-content:space-between;align-items:center;padding:16px 0;border-bottom:1px solid var(--borda);font-size:16px;}
    .status-row:last-child{border-bottom:none;margin-bottom:20px;}
    .status-label{color:var(--texto-secundario);font-size:14px;text-transform:uppercase;letter-spacing:1px;}
    .status-value{font-weight:bold;font-size:18px;}
    select,input[type="time"]{font-size:18px;padding:14px;width:100%;background:var(--bg-input);border:1px solid var(--borda);color:var(--texto-claro);border-radius:10px;margin-bottom:20px;box-sizing:border-box;text-align:center;outline:none;transition:border 0.3s;font-family:inherit;}
    select:focus,input[type="time"]:focus{border-color:var(--destaque);}
    .lbl-input{display:block;text-align:left;color:var(--texto-secundario);font-size:13px;text-transform:uppercase;letter-spacing:1px;margin-bottom:8px;font-weight:bold;}
    .dias-grid{display:flex;justify-content:space-between;margin-bottom:25px;gap:6px;}
    .dia-btn{flex:1;padding:14px 0;background:var(--bg-input);border-radius:10px;text-align:center;cursor:pointer;font-weight:bold;color:var(--texto-secundario);user-select:none;transition:all 0.3s;border:1px solid var(--borda);font-size:15px;}
    .dia-btn.active{background:rgba(0,210,255,0.15);color:var(--destaque);border-color:var(--destaque);box-shadow:0 0 15px rgba(0,210,255,0.2);}
    .toggle-container{display:flex;align-items:center;justify-content:center;padding:20px;background:var(--bg-input);border-radius:12px;margin-bottom:20px;border:1px solid var(--borda);}
    .toggle-container label{font-size:16px;font-weight:bold;color:var(--texto-claro);cursor:pointer;display:flex;align-items:center;width:100%;justify-content:center;}
    .toggle-container input{transform:scale(1.6);margin-right:15px;accent-color:var(--destaque);cursor:pointer;}
  </style>
  <script>
    var agendas=[],diasMarcados=[false,false,false,false,false,false,false];
    function abrirAba(nome){document.querySelectorAll('.content,.tab').forEach(el=>el.classList.remove('active'));document.getElementById(nome).classList.add('active');event.currentTarget.classList.add('active');}
    function atualizarRelogioApp(){var d=new Date();document.getElementById("horaApp").innerHTML=String(d.getHours()).padStart(2,'0')+":"+String(d.getMinutes()).padStart(2,'0')+":"+String(d.getSeconds()).padStart(2,'0');setTimeout(atualizarRelogioApp,1000);}
    function iniciar(){atualizarRelogioApp();fetch('/dados').then(r=>r.json()).then(d=>{var st=document.getElementById('statusTxt');st.innerText=d.rele?"ATIVADO":"DESATIVADO";st.style.color=d.rele?"var(--sucesso)":"var(--erro)";agendas=d.agendas;mudarSlot();});}
    function mudarSlot(){var ag=agendas[document.getElementById('ag_id').value];document.getElementById('onTime').value=ag.on;document.getElementById('offTime').value=ag.off;document.getElementById('checkAtivo').checked=ag.atv;for(let i=0;i<7;i++){diasMarcados[i]=ag.d[i];var btn=document.getElementById('dia'+i);diasMarcados[i]?btn.classList.add('active'):btn.classList.remove('active');}}
    function alternarDia(dia){diasMarcados[dia]=!diasMarcados[dia];var btn=document.getElementById('dia'+dia);diasMarcados[dia]?btn.classList.add('active'):btn.classList.remove('active');}
    function salvar(){var id=document.getElementById('ag_id').value,on=document.getElementById('onTime').value||"00:00",off=document.getElementById('offTime').value||"00:00",atv=document.getElementById('checkAtivo').checked?1:0,d=diasMarcados.map(x=>x?1:0).join('');window.location.href="/salvar?id="+id+"&on="+on+"&off="+off+"&d="+d+"&atv="+atv;}
    function sincronizar(){var d=new Date();window.location.href="/sync?ano="+d.getFullYear()+"&mes="+(d.getMonth()+1)+"&dia="+d.getDate()+"&h="+d.getHours()+"&m="+d.getMinutes()+"&s="+d.getSeconds();}
    function manual(estado){window.location.href="/toggle?set="+estado;}
    window.onload=iniciar;
  </script>
</head>
<body>
  <div class="header">ESP32 <span>SMART TIMER</span></div>
  <div class="tabs"><div class="tab active" onclick="abrirAba('abaHome')">Controle</div><div class="tab" onclick="abrirAba('abaAgendador')">Automação</div></div>
  <div id="abaHome" class="content active"><div class="card"><div class="clock" id="horaApp">00:00:00</div><div class="status-row"><span class="status-label">Carga / Relé</span><span class="status-value" id="statusTxt" style="color:var(--destaque);">CARREGANDO...</span></div><div class="status-row"><span class="status-label">Módulo RTC</span><span class="status-value" style="color:var(--sucesso);">ONLINE</span></div><button onclick="manual(1)" class="btn btn-on">Ligar Carga</button><button onclick="manual(0)" class="btn btn-off">Desligar Carga</button><button onclick="sincronizar()" class="btn btn-sync">Sincronizar Hora via Rede</button></div></div>
  <div id="abaAgendador" class="content"><div class="card"><span class="lbl-input">Selecione o Slot de Memória</span><select id="ag_id" onchange="mudarSlot()"><option value="0">[ 01 ] Regra de Automação</option><option value="1">[ 02 ] Regra de Automação</option><option value="2">[ 03 ] Regra de Automação</option><option value="3">[ 04 ] Regra de Automação</option><option value="4">[ 05 ] Regra de Automação</option><option value="5">[ 06 ] Regra de Automação</option><option value="6">[ 07 ] Regra de Automação</option><option value="7">[ 08 ] Regra de Automação</option><option value="8">[ 09 ] Regra de Automação</option><option value="9">[ 10 ] Regra de Automação</option></select><span class="lbl-input">Hora de Ativação (ON)</span><input type="time" id="onTime"><span class="lbl-input">Hora de Desativação (OFF)</span><input type="time" id="offTime"><span class="lbl-input">Dias de Execução</span><div class="dias-grid"><div class="dia-btn" id="dia0" onclick="alternarDia(0)">D</div><div class="dia-btn" id="dia1" onclick="alternarDia(1)">S</div><div class="dia-btn" id="dia2" onclick="alternarDia(2)">T</div><div class="dia-btn" id="dia3" onclick="alternarDia(3)">Q</div><div class="dia-btn" id="dia4" onclick="alternarDia(4)">Q</div><div class="dia-btn" id="dia5" onclick="alternarDia(5)">S</div><div class="dia-btn" id="dia6" onclick="alternarDia(6)">S</div></div><div class="toggle-container"><label><input type="checkbox" id="checkAtivo"> ATIVAR ESTA REGRA</label></div><button onclick="salvar()" class="btn btn-sync">Gravar no Microcontrolador</button></div></div>
</body>
</html>
)rawliteral";

void lidarComRaiz() { 
  server.send(200, "text/html", paginaHTML); 
}

void lidarComDados() {
  String json = "{\"rele\":" + String(estadoRele ? "true" : "false") + ",\"agendas\":[";
  for(int i = 0; i < 10; i++) {
    char buf[120];
    sprintf(buf, "{\"on\":\"%02d:%02d\",\"off\":\"%02d:%02d\",\"atv\":%s,\"d\":[%d,%d,%d,%d,%d,%d,%d]}",
      agendas[i].onH, agendas[i].onM, agendas[i].offH, agendas[i].offM,
      agendas[i].ativo ? "true" : "false",
      agendas[i].dias[0], agendas[i].dias[1], agendas[i].dias[2], agendas[i].dias[3],
      agendas[i].dias[4], agendas[i].dias[5], agendas[i].dias[6]);
    json += buf;
    if(i < 9) json += ",";
  }
  server.send(200, "application/json", json + "]}");
}

void lidarComSalvar() {
  if (server.hasArg("id") && server.hasArg("on") && server.hasArg("off") && server.hasArg("d") && server.hasArg("atv")) {
    int id = server.arg("id").toInt();
    if(id >= 0 && id < 10) {
      sscanf(server.arg("on").c_str(), "%hhu:%hhu", &agendas[id].onH, &agendas[id].onM);
      sscanf(server.arg("off").c_str(), "%hhu:%hhu", &agendas[id].offH, &agendas[id].offM);
      String dStr = server.arg("d");
      for(int i = 0; i < 7; i++) agendas[id].dias[i] = (dStr[i] == '1');
      agendas[id].ativo = (server.arg("atv") == "1");
      preferences.putBytes("agendas", &agendas, sizeof(agendas));
    }
  }
  server.sendHeader("Location", "/");
  server.send(303);
}

void lidarComToggle() {
  if (server.hasArg("set")) {
    estadoRele = (server.arg("set") == "1");
    digitalWrite(RELE_PIN, !estadoRele);
    preferences.putBool("rele_status", estadoRele);
  }
  server.sendHeader("Location", "/");
  server.send(303);
}

void lidarComSync() {
  if (server.hasArg("ano")) {
    rtc.adjust(DateTime(server.arg("ano").toInt(), server.arg("mes").toInt(), server.arg("dia").toInt(), server.arg("h").toInt(), server.arg("m").toInt(), server.arg("s").toInt()));
  }
  server.sendHeader("Location", "/");
  server.send(303);
}

void setup() {
  Serial.begin(115200);
  pinMode(RELE_PIN, OUTPUT);
  digitalWrite(RELE_PIN, HIGH); 
  pinMode(BOTAO_PIN, INPUT_PULLUP);
  pinMode(BOTAO_BOOT, INPUT_PULLUP);
  lcd.begin(16, 2);
  lcd.print("Iniciando...");
  Wire.begin(21, 22); 
  
  if (!rtc.begin()) {
    lcd.setCursor(0, 1);
    lcd.print("RTC Falhou!");
    while (1);
  }

  preferences.begin("sistema", false); 
  estadoRele = preferences.getBool("rele_status", false); 
  digitalWrite(RELE_PIN, !estadoRele);
  
  if (preferences.getBytesLength("agendas") == sizeof(agendas)) {
    preferences.getBytes("agendas", &agendas, sizeof(agendas));
  } else {
    preferences.putBytes("agendas", &agendas, sizeof(agendas));
  }

  WiFi.softAP(ssid, password);
  server.on("/", lidarComRaiz);
  server.on("/dados", lidarComDados);
  server.on("/salvar", lidarComSalvar);
  server.on("/toggle", lidarComToggle);
  server.on("/sync", lidarComSync);
  server.begin();
  lcd.clear();
}

void loop() {
  server.handleClient();
  
  static unsigned long ultimoTempo = 0;
  if (millis() - ultimoTempo > 1000) {
    ultimoTempo = millis();
    DateTime agora = rtc.now();
    
    lcd.setCursor(0, 0);
    char buf1[17];
    snprintf(buf1, sizeof(buf1), "Hora: %02d:%02d:%02d", agora.hour(), agora.minute(), agora.second());
    lcd.print(buf1);
    lcd.setCursor(0, 1);
    lcd.print(estadoRele ? "Status: LIGADO  " : "Status: DESLIG. ");

    int mAtual = agora.minute();
    if (mAtual != ultimoMinutoVerificado) {
      ultimoMinutoVerificado = mAtual;
      int hAtual = agora.hour();
      int dAtual = agora.dayOfTheWeek(); 

      for (int i = 0; i < 10; i++) {
        if (agendas[i].ativo && agendas[i].dias[dAtual]) {
          if (hAtual == agendas[i].onH && mAtual == agendas[i].onM) {
            estadoRele = true;
            digitalWrite(RELE_PIN, LOW); 
            preferences.putBool("rele_status", estadoRele);
          } else if (hAtual == agendas[i].offH && mAtual == agendas[i].offM) {
            estadoRele = false;
            digitalWrite(RELE_PIN, HIGH); 
            preferences.putBool("rele_status", estadoRele);
          }
        }
      }
    }
  }

  bool leituraBotao = digitalRead(BOTAO_PIN);
  if (leituraBotao == LOW && estadoBotaoAnterior == HIGH) {
    estadoRele = !estadoRele;
    digitalWrite(RELE_PIN, !estadoRele); 
    preferences.putBool("rele_status", estadoRele); 
    delay(50);
  }
  estadoBotaoAnterior = leituraBotao;

  if (digitalRead(BOTAO_BOOT) == LOW) {
    delay(3000); 
    if (digitalRead(BOTAO_BOOT) == LOW) {
      preferences.clear();
      lcd.clear();
      lcd.print("Memoria Limpa");
      delay(2000);
      ESP.restart(); 
    }
  }
}
