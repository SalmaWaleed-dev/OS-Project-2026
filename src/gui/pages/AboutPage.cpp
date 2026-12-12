#include "AboutPage.h"
namespace nexora {
AboutPage::AboutPage(QWidget *p):Canvas(p) {
    setObjectName("aboutPage");
    back_=theme::backButton(this);
    connect(back_,&QPushButton::clicked,this,&AboutPage::backRequested);
    title_=label(tr("About Nexora"));
    body_=label(tr("Network Chat uses TCP/IP to connect up to ten people on a trusted network. Messages are unencrypted.\n\nLocal Chat uses shared memory, a semaphore and a circular queue to connect separate windows on this device.\n\nClosing the host ends the room. Nexora does not save chat history."));
    body_->setWordWrap(true);
}
void AboutPage::arrange() {
    place(back_,{26,17,36,36});place(title_,{110,54,456,55},29,800);
    place(body_,{116,111,444,253},16.4);
}
}
