#include "game/Localization.hpp"

#include <array>

namespace gdp::game {
namespace {
struct Translation { std::string_view key; std::string_view portuguese; };
constexpr auto catalog = std::to_array<Translation>({
    {"INDUSTRIAL COMPLEX", "COMPLEXO INDUSTRIAL"},
    {"TEST MODE", "MODO DE TESTE"}, {"CAMPAIGN / STORY", "CAMPANHA / HISTÓRIA"},
    {"WEAPON DEMO", "DEMONSTRAÇÃO DE ARMAS"},
    {"1 CARBINE  2 PISTOL  3 KNIFE  4 GRENADE", "1 CARABINA  2 PISTOLA  3 FACA  4 GRANADA"},
    {"5 SNIPER  6 SHOTGUN  7 SMG", "5 PRECISÃO  6 ESCOPETA  7 SUBMETRALHADORA"},
    {"SETTINGS", "CONFIGURAÇÕES"}, {"QUIT GAME", "SAIR DO JOGO"},
    {"SEND FEEDBACK", "ENVIAR FEEDBACK"},
    {"CHOOSE A CATEGORY", "ESCOLHA UMA CATEGORIA"},
    {"BUG", "ERRO"}, {"GAMEPLAY", "JOGABILIDADE"},
    {"UPDATE IDEA", "IDEIA DE ATUALIZAÇÃO"},
    {"WRITE MESSAGE", "ESCREVER MENSAGEM"}, {"SEND", "ENVIAR"},
    {"TYPE MESSAGE - ENTER TO FINISH", "DIGITE - ENTER PARA TERMINAR"},
    {"SENDING - PLEASE WAIT", "ENVIANDO - AGUARDE"},
    {"ONLY YOUR MESSAGE AND SYSTEM INFO ARE SENT", "SÓ MENSAGEM E SISTEMA SÃO ENVIADOS"},
    {"FEEDBACK SENT - THANK YOU", "FEEDBACK ENVIADO - OBRIGADO"},
    {"SEND FAILED - TRY AGAIN", "FALHA NO ENVIO - TENTE NOVAMENTE"},
    {"SEND FAILED - CURL UNAVAILABLE", "FALHA NO ENVIO - CURL INDISPONÍVEL"},
    {"TEXT INPUT UNAVAILABLE", "DIGITAÇÃO INDISPONÍVEL"},
    {"3 SAVES  -  10 FLOORS", "3 SAVES  -  10 ANDARES"},
    {"CAMPAIGN - SLOT", "CAMPANHA - SLOT"}, {"CAMPAIGN", "CAMPANHA"},
    {"UNAVAILABLE SAVE", "SAVE INDISPONÍVEL"}, {"EMPTY", "VAZIO"},
    {"CHECKPOINT: START OF EACH FLOOR", "SAVE NO INÍCIO DE CADA ANDAR"},
    {"CONTINUE", "CONTINUAR"}, {"NEW GAME", "NOVO JOGO"}, {"BACK", "VOLTAR"},
    {"BASE DIFFICULTY", "DIFICULDADE BASE"},
    {"THREAT INCREASES EACH FLOOR", "DIFICULDADE AUMENTA A CADA ANDAR"},
    {"EASY", "FÁCIL"}, {"NORMAL", "NORMAL"}, {"HARD", "DIFÍCIL"},
    {"REPLACE SLOT", "SUBSTITUIR SLOT"},
    {"THE PREVIOUS SAVE WILL BE REPLACED", "O SAVE ANTERIOR SERÁ SUBSTITUÍDO"},
    {"DELETE SAVE", "EXCLUIR SAVE"},
    {"DELETE SAVE IN SLOT", "EXCLUIR SAVE DO SLOT"},
    {"PROGRESS IN THIS SLOT WILL BE ERASED", "O PROGRESSO DESTE SLOT SERÁ APAGADO"},
    {"SAVE DELETED", "SAVE EXCLUÍDO"},
    {"COULD NOT DELETE SAVE", "NÃO FOI POSSÍVEL EXCLUIR O SAVE"},
    {"CANCEL", "CANCELAR"}, {"START NEW GAME", "INICIAR NOVO JOGO"},
    {"HARD ONLY - TIMER RUNS WHILE PAUSED", "DIFÍCIL - TEMPO CORRE DURANTE A PAUSA"},
    {"START RUN", "INICIAR PARTIDA"}, {"LEADERBOARD", "CLASSIFICAÇÃO"},
    {"LOCAL LEADERBOARD", "CLASSIFICAÇÃO LOCAL"}, {"BEST SEED", "MELHOR SEED"},
    {"TOP 10 - HARD - THIS COMPUTER", "TOP 10 - DIFÍCIL - NESTE COMPUTADOR"},
    {"NO FINISHED RUNS YET", "NENHUMA PARTIDA CONCLUÍDA"},
    {"CHANGES ARE SAVED AUTOMATICALLY", "ALTERAÇÕES SALVAS AUTOMATICAMENTE"},
    {"INTERFACE SCALE", "ESCALA DA INTERFACE"},
    {"UI SCALE MODE", "MODO DE ESCALA DA INTERFACE"},
    {"UI SCALE", "ESCALA DA INTERFACE"},
    {"AUTO", "AUTOMÁTICO"}, {"MANUAL", "MANUAL"},
    {"VIDEO", "VÍDEO"}, {"KEYBOARD", "TECLADO"},
    {"MAPPING", "MAPEAMENTO"},
    {"DISPLAY", "TELA"}, {"AUDIO", "ÁUDIO"}, {"CONTROLS", "CONTROLES"},
    {"LANGUAGE", "IDIOMA"}, {"ENGLISH", "ENGLISH"},
    {"FIELD OF VIEW", "CAMPO DE VISÃO"}, {"GRAPHICS", "GRÁFICOS"}, {"QUALITY", "QUALIDADE"},
    {"SHADOWS", "SOMBRAS"}, {"DETAILED MATERIALS", "MATERIAIS DETALHADOS"},
    {"RENDER SCALE", "ESCALA DE RENDERIZAÇÃO"}, {"LIGHTS", "LUZES"},
    {"CUSTOM", "PERSONALIZADO"},
    {"RESOLUTION", "RESOLUÇÃO"}, {"FULLSCREEN", "TELA CHEIA"},
    {"ON", "LIGADO"}, {"OFF", "DESLIGADO"},
    {"POTATO", "BATATA"}, {"LOW", "BAIXO"}, {"MEDIUM", "MÉDIO"}, {"HIGH", "ALTO"},
    {"MASTER", "GERAL"}, {"EFFECTS", "EFEITOS"}, {"AMBIENT", "AMBIENTE"},
    {"UI VOLUME", "VOLUME DA INTERFACE"}, {"UI", "INTERFACE"},
    {"SENSITIVITY", "SENSIBILIDADE"}, {"INVERT MOUSE Y", "INVERTER EIXO Y"},
    {"CHOOSE INPUT DEVICE", "ESCOLHA O DISPOSITIVO"},
    {"KEYBOARD / MOUSE", "TECLADO / MOUSE"}, {"CONTROLLER", "CONTROLE"},
    {"VIBRATION", "VIBRAÇÃO"}, {"VIBRATION STRENGTH", "INTENSIDADE DA VIBRAÇÃO"},
    {"MOVE STICK", "ANALÓGICO DE MOVIMENTO"}, {"LEFT STICK", "ANALÓGICO ESQUERDO"},
    {"RIGHT STICK", "ANALÓGICO DIREITO"},
    {"LOOK HORIZONTAL", "CÂMERA HORIZONTAL"}, {"LOOK VERTICAL", "CÂMERA VERTICAL"},
    {"AIM SENSITIVITY", "SENSIBILIDADE AO MIRAR"},
    {"MOVE DEADZONE", "ZONA MORTA DO MOVIMENTO"},
    {"LOOK DEADZONE", "ZONA MORTA DA CÂMERA"},
    {"INVERT LOOK Y", "INVERTER CÂMERA Y"},
    {"MOVE STICK ALSO CHANGES LOOK STICK", "TROCAR MOVIMENTO TAMBÉM TROCA A CÂMERA"},
    {"MOVE STICK IN CONTROLLER - BUTTONS OPTIONAL", "ANALÓGICO NO MENU CONTROLE - BOTÕES OPCIONAIS"},
    {"REMAP BUTTONS", "REMAPEAR BOTÕES"},
    {"MENU BUTTONS STAY FIXED", "BOTÕES DO MENU PERMANECEM FIXOS"},
    {"PAD BINDINGS 1/2", "BOTÕES DO CONTROLE 1/2"},
    {"PAD BINDINGS 2/2", "BOTÕES DO CONTROLE 2/2"},
    {"PRESS BUTTON - OPTIONS / ESC CANCEL", "APERTE UM BOTÃO - OPTIONS / ESC CANCELA"},
    {"UNBOUND", "SEM COMANDO"},
    {"INVERT Y", "INVERTER Y"}, {"REMAP KEYS / MOUSE", "REMAPEAR TECLAS / MOUSE"},
    {"ESC / F3 RESERVED - MENU KEYS STAY FIXED", "ESC/F3 RESERVADOS - TECLAS FIXAS NOS MENUS"},
    {"KEY BINDINGS 1/2", "TECLAS 1/2"}, {"KEY BINDINGS 2/2", "TECLAS 2/2"},
    {"KEY / MOUSE / WHEEL - ESC CANCEL", "TECLA / MOUSE / SCROLL - ESC CANCELA"},
    {"SELECT TO REMAP - DUPLICATES SWAP", "SELECIONE - TECLA REPETIDA TROCA AÇÕES"},
    {"NEXT PAGE", "PRÓXIMA PÁGINA"}, {"PREVIOUS PAGE", "PÁGINA ANTERIOR"},
    {"RESET DEFAULTS", "RESTAURAR PADRÃO"},
    {"DEFAULT BINDINGS RESTORED", "CONTROLES PADRÃO RESTAURADOS"},
    {"BINDING SWAPPED:", "COMANDO TROCADO:"},
    {"MOVE", "MOVER"}, {"PERFORMANCE", "DESEMPENHO"},
    {"FORWARD", "AVANÇAR"}, {"BACKWARD", "RECUAR"},
    {"STRAFE LEFT", "MOVER À ESQUERDA"}, {"STRAFE RIGHT", "MOVER À DIREITA"},
    {"QUIET WALK", "ANDAR SILENCIOSO"}, {"CROUCH", "AGACHAR"}, {"JUMP", "PULAR"},
    {"FIRE", "ATIRAR"}, {"AIM", "MIRAR"}, {"RELOAD", "RECARREGAR"},
    {"INTERACT", "INTERAGIR"}, {"FLASHLIGHT", "LANTERNA"}, {"DROP WEAPON", "LARGAR ARMA"},
    {"PRIMARY WEAPON", "ARMA PRIMÁRIA"}, {"SECONDARY WEAPON", "ARMA SECUNDÁRIA"},
    {"KNIFE SLOT", "SLOT DA FACA"}, {"GRENADE", "GRANADA"},
    {"QUICK MELEE", "GOLPE RÁPIDO"},
    {"SPECIAL ITEM (RESERVED)", "ITEM ESPECIAL (RESERVADO)"},
    {"LAST WEAPON", "ÚLTIMA ARMA"}, {"INFORMATION", "INFORMAÇÕES"},
    {"NEXT WEAPON", "PRÓXIMA ARMA"}, {"PREVIOUS WEAPON", "ARMA ANTERIOR"},
    {"EXIT GAME?", "SAIR DO JOGO?"}, {"EXIT GAME", "SAIR DO JOGO"}, {"EXIT", "SAIR"},
    {"RESUME GAME", "CONTINUAR JOGO"},
    {"RETURN TO MAIN MENU?", "VOLTAR AO MENU PRINCIPAL?"},
    {"RETURN TO MAIN MENU", "VOLTAR AO MENU PRINCIPAL"},
    {"CONFIGURATION", "CONFIGURAÇÃO"},
    {"RESTART RUN?", "REINICIAR PARTIDA?"},
    {"RESTART", "REINICIAR"}, {"RETURN", "VOLTAR"},
    {"PAUSED", "PAUSADO"}, {"RESUME", "CONTINUAR"}, {"RESTART RUN", "REINICIAR PARTIDA"},
    {"MAIN MENU", "MENU PRINCIPAL"}, {"FLOOR CLEAR", "ANDAR CONCLUÍDO"},
    {"CAMPAIGN CLEAR", "CAMPANHA CONCLUÍDA"}, {"VICTORY", "VITÓRIA"}, {"DEFEAT", "DERROTA"},
    {"NEW RECORD", "NOVO RECORDE"}, {"NEXT FLOOR", "PRÓXIMO ANDAR"},
    {"NEW RUN", "NOVA PARTIDA"}, {"NEXT SEED", "PRÓXIMA SEED"},
    {"REPLAY FLOOR", "REPETIR ANDAR"}, {"REPLAY SEED", "REPETIR SEED"},
    {"HEALTH", "VIDA"}, {"ARMOR", "COLETE"}, {"KEYS", "CHAVES"},
    {"KNIFE", "FACA"}, {"CARBINE", "CARABINA"}, {"PISTOL", "PISTOLA"},
    {"SNIPER", "PRECISÃO"}, {"SHOTGUN", "ESCOPETA"}, {"SMG", "SUBMETRALHADORA"},
    {"READY", "PRONTA"}, {"LV", "NV"}, {"LIGHT ON", "LANTERNA LIGADA"},
    {"Capacity +1 magazine / +4 shells", "Capacidade +1 pente / +4 cartuchos"},
    {"LOCKDOWN", "CONFINAMENTO"}, {"EVENT STANDBY", "EVENTO EM ESPERA"},
    {"EVENT ACTIVE", "EVENTO ATIVO"}, {"EVENT CLEAR", "EVENTO CONCLUÍDO"},
    {"OPEN DOOR", "ABRIR PORTA"}, {"DOOR LOCKED", "PORTA TRANCADA"},
    {"USE TERMINAL", "USAR TERMINAL"}, {"SUPPLIES ACQUIRED", "SUPRIMENTOS OBTIDOS"},
    {"RESTOCK", "REABASTECER"},
    {"EVENT START", "EVENTO INICIADO"}, {"NEW WAVE", "NOVA ONDA"},
    {"SECTOR CLEAR", "SETOR CONCLUÍDO"}, {"LEVEL UP", "NOVO NÍVEL"},
    {"WEAPON DROPPED", "ARMA LARGADA"}, {"KNIFE CANNOT DROP", "NÃO PODE LARGAR A FACA"},
    {"NEED SPACE / WAIT", "SEM ESPAÇO / AGUARDE"}, {"RUN STATUS", "DADOS DA PARTIDA"},
    {"SCORE", "PONTOS"}, {"KILLS", "ABATES"}, {"EVENTS", "EVENTOS"},
    {"LOOT", "COLETAS"}, {"TIME", "TEMPO"}, {"FLOOR", "ANDAR"},
    {"MISSION", "MISSÃO"}, {"MISSION COMPLETE", "MISSÃO CONCLUÍDA"},
    {"MISSION UNKNOWN", "MISSÃO DESCONHECIDA"},
    {"MISSION: KEY + ARENA", "MISSÃO: CHAVE + ARENA"},
    {"MISSION 0/2: KEY 0/1 ARENA 0/1", "MISSÃO 0/2: CHAVE 0/1 ARENA 0/1"},
    {"MISSION 1/2: KEY 1/1 ARENA 0/1", "MISSÃO 1/2: CHAVE 1/1 ARENA 0/1"},
    {"MISSION 1/2: KEY 0/1 ARENA 1/1", "MISSÃO 1/2: CHAVE 0/1 ARENA 1/1"},
    {"MISSION 2/2: KEY 1/1 ARENA 1/1", "MISSÃO 2/2: CHAVE 1/1 ARENA 1/1"},
    {"BOSS ALIVE", "CHEFE VIVO"}, {"BOSS DOWN", "CHEFE DERROTADO"},
    {"EXIT LOCKED", "SAÍDA BLOQUEADA"}, {"EXIT READY", "SAÍDA LIBERADA"},
    {"THREAT", "AMEAÇA"}, {"MAP", "MAPA"}, {"OBJECTIVE", "OBJETIVO"},
    {"REACH BOSS", "CHEGUE AO CHEFE"}, {"DEFEAT BOSS", "DERROTE O CHEFE"},
    {"DEFEAT REMAINING ENEMIES", "ELIMINE OS INIMIGOS RESTANTES"},
    {"TEST ARENA", "ÁREA DE TESTES"}, {"BOSS", "CHEFE"},
    {"ACTIVATE EXIT", "ATIVE A SAÍDA"},
    {"SECURE ARENA", "CONTROLE A ARENA"},
    {"RECOVER KEY", "RECUPERE A CHAVE"},
    {"ACTIVATE TERMINAL", "ATIVE O TERMINAL"},
    {"CLEAR AMBUSH", "ELIMINE A EMBOSCADA"},
    {"COMPLETE MISSION", "CONCLUA A MISSÃO"},
    {"CLEAR ENCOUNTER TO UNLOCK", "ELIMINE OS INIMIGOS PARA LIBERAR"},
    {"ASCEND FLOOR", "SUBIR ANDAR"}, {"FINISH CAMPAIGN", "CONCLUIR CAMPANHA"},
    {"PHASE 1/3 RANGE", "FASE 1/3 DISTÂNCIA"}, {"PHASE 2/3 PRESSURE", "FASE 2/3 PRESSÃO"},
    {"PHASE 3/3 PURSUIT", "FASE 3/3 PERSEGUIÇÃO"}, {"BEST", "MELHOR"},
    {"ARROWS", "SETAS"}, {"SELECT", "SELECIONE"}, {"ADJUST", "AJUSTE"},
    {"CONFIRM", "CONFIRME"}, {"MENUS", "MENUS"}, {"PAUSE / MENU", "PAUSA / MENU"},
    {"RUN INFO", "DADOS DA PARTIDA"}, {"DROP GUN", "LARGAR ARMA"},
    {"LAST / CYCLE WEAPON", "ÚLTIMA / TROCAR ARMA"},
    {"Run", "Partida"}, {"Ammo", "Munição"}, {"Keys", "Chaves"},
    {"Lv", "Nv"}, {"Score", "Pontos"}, {"Floor", "Andar"}, {"Time", "Tempo"},
    {"Best", "Melhor"}, {"Room", "Sala"}, {"Event", "Evento"},
    {"Lockdown", "Confinamento"}, {"SupplyDrop", "Suprimentos"},
    {"Ambush", "Emboscada"}, {"Recovery", "Recuperação"},
    {"Standby", "Espera"}, {"Active", "Ativo"}, {"Completed", "Concluído"},
});
constexpr bool word(const unsigned char c) noexcept {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')
        || (c >= '0' && c <= '9') || c == '_' || c >= 128U;
}
} // namespace

std::string localize(const gameplay::Language language, const std::string_view source)
{
    if (language != gameplay::Language::PortugueseBrazil) return std::string{source};
    for (const auto& item : catalog) if (source == item.key) return std::string{item.portuguese};
    std::string result;
    result.reserve(source.size());
    // Longest catalog phrase at whole-word boundaries covers numeric HUD/saves labels.
    // Bracketed bindings stay literal: [SPACE], [WHEEL UP], custom keys, etc.
    bool binding = false;
    for (std::size_t i = 0U; i < source.size();) {
        if (source[i] == '[') binding = true;
        if (source[i] == ']') binding = false;
        const Translation* match = nullptr;
        if (!binding && (i == 0U || !word(static_cast<unsigned char>(source[i - 1U])))) {
            for (const auto& item : catalog) {
                const auto end = i + item.key.size();
                if (source.substr(i).starts_with(item.key)
                    && (end == source.size() || !word(static_cast<unsigned char>(source[end])))
                    && (!match || item.key.size() > match->key.size())) match = &item;
            }
        }
        if (match) { result += match->portuguese; i += match->key.size(); }
        else result += source[i++];
    }
    return result;
}

std::uint32_t nextUiCodepoint(const std::string_view text, std::size_t& offset) noexcept
{
    if (offset >= text.size()) return 0U;
    const auto first = static_cast<unsigned char>(text[offset++]);
    if (first < 128U) return first;
    const unsigned count = first >= 0xC2U && first <= 0xDFU ? 1U
        : first >= 0xE0U && first <= 0xEFU ? 2U : first >= 0xF0U && first <= 0xF4U ? 3U : 0U;
    if (count == 0U || text.size() - offset < count) return '?';
    std::uint32_t codepoint = first & ((1U << (6U - count)) - 1U);
    for (unsigned i = 0U; i < count; ++i) {
        const auto byte = static_cast<unsigned char>(text[offset + i]);
        if ((byte & 0xC0U) != 0x80U) return '?';
        codepoint = (codepoint << 6U) | (byte & 0x3FU);
    }
    if ((count == 1U && codepoint < 0x80U) || (count == 2U && codepoint < 0x800U)
        || (count == 3U && codepoint < 0x10000U) || codepoint > 0x10FFFFU
        || (codepoint >= 0xD800U && codepoint <= 0xDFFFU)) return '?';
    offset += count;
    return codepoint;
}

std::size_t uiTextLength(const std::string_view text) noexcept
{
    std::size_t count = 0U, offset = 0U;
    while (offset < text.size()) { (void)nextUiCodepoint(text, offset); ++count; }
    return count;
}

void popUiCodepoint(std::string& text) noexcept
{
    if (text.empty()) return;
    auto start = text.size() - 1U;
    while (start > 0U && (static_cast<unsigned char>(text[start]) & 0xC0U) == 0x80U) --start;
    text.resize(start);
}
} // namespace gdp::game
