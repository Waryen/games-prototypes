#include "script.hpp"

const char* faceName(Face f) {
  switch (f) {
    case Face::Agent: return "CORBEAU";
    case Face::Commander: return "COMMANDANT VALMONT";
    default: return "LÉNA - TRANSMISSIONS";
  }
}

const std::vector<Line> kBriefing = {
    {Face::Commander, "Corbeau, ici Valmont. Tu me reçois ?", ""},
    {Face::Agent, "Cinq sur cinq, commandant. Je suis sur le quai de chargement.", ""},
    {Face::Commander, "Une cellule dissidente occupe cette usine d'armement. Ils ont amorcé une charge dans la chambre nord. Si elle explose, toute la vallée y passe.", ""},
    {Face::Agent, "Combien de temps ?", ""},
    {Face::Commander, "Quinze minutes. Et personne ne doit savoir que tu es là. C'est une mission d'infiltration : évite les gardes, ne les affronte pas.", ""},
    {Face::Operator, "Ton radar affiche les gardes et leur champ de vision. En cas d'alerte, ils le brouillent : casse la ligne de vue et cache-toi jusqu'à la fin du décompte.", ""},
    {Face::Operator, "Ils entendent aussi. Courir s'entend, surtout sur le métal. Plaque-toi au mur et frappe pour attirer un garde, puis contourne-le.", ""},
    {Face::Agent, "Et pour atteindre la charge ?", ""},
    {Face::Operator, "Trois accès : la porte blindée avec une carte niveau 1, les conduits de la chaufferie, ou la passerelle au-dessus du hall.", ""},
    {Face::Commander, "Trouve la charge, maintiens E pour la désamorcer. Tout repose sur toi, Corbeau.", ""},
    {Face::Operator, "Je te rappelle les commandes.", "controls"},
};

const std::vector<Line> kDebrief = {
    {Face::Agent, "Ici Corbeau. Charge désamorcée.", ""},
    {Face::Commander, "Bien joué. La vallée ne saura jamais ce qu'elle te doit.", ""},
    {Face::Operator, "L'hélicoptère est en route. Point d'extraction sur le toit, trois minutes.", ""},
    {Face::Agent, "Trois minutes. Le temps de remettre de l'ordre derrière moi.", ""},
};

const std::vector<Line> kRoomAdvice = {
    {Face::Commander, "Le couloir est étroit. Plaque-toi au mur pour regarder derrière les angles.", "corrS"},
    {Face::Commander, "Le hall d'assemblage. Les tapis laissent passer un homme couché, et la rampe à l'est monte à la passerelle.", "hall"},
    {Face::Commander, "La salle de contrôle. La carte d'accès doit traîner sur un bureau. Attention à la caméra.", "control"},
    {Face::Commander, "La chaufferie. Le sol est en caillebotis : marche doucement. Le conduit est au nord-est.", "boiler"},
    {Face::Commander, "L'entrepôt. On y a repéré un silencieux, au fond, côté sud-est.", "warehouse"},
    {Face::Commander, "Couloir sécurisé. La caméra balaie la porte blindée : passe quand elle se détourne.", "corrN"},
    {Face::Commander, "La charge est devant toi ! Occupe-toi des deux sentinelles, puis maintiens E.", "bomb"},
};

const std::vector<std::pair<std::string, std::string>> kControls = {
    {"WASD / FLÈCHES", "Se déplacer"},     {"SHIFT", "Marcher sans bruit"},
    {"C", "S'accroupir, ramper"},          {"ESPACE", "Tirer"},
    {"E", "Étrangler / désamorcer"},       {"F", "Frapper au mur"},
    {"V", "Vue subjective"},               {"H", "Utiliser une ration"},
    {"B", "Enfiler le carton"},            {"TAB / ÉCHAP", "Pause"},
    {"R", "Recommencer"},                  {"F11 / F2", "Plein écran / CRT"},
};
